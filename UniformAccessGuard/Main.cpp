#include "MonitorForm.h"
#include "UniformSetupForm.h"
#include "AlertLogForm.h"
#include "CameraSelectForm.h"
#include "AlertSystem.h"
#include "AppState.h"
#include "UniformAnalysis.h"
#include "ImageUtils.h"
#include "MonitorVision.h"
#include "CameraManager.h"

#pragma managed(push, off)
#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/videoio.hpp>
#include <cmath>
#pragma managed(pop)

using namespace System;
using namespace System::Windows::Forms;

ref class BenchStopper {
public:
	Form^ Target;
	Timer^ TimerObj;
	System::Diagnostics::Stopwatch^ Watch;
	double ElapsedSec;
	System::Void OnTick(Object^, EventArgs^) {
		if (Watch != nullptr) {
			Watch->Stop();
			ElapsedSec = Watch->Elapsed.TotalSeconds;
		}
		if (TimerObj != nullptr) TimerObj->Stop();
		if (Target != nullptr && !Target->IsDisposed) Target->Close();
	}
};

ref class MockMjpegServer {
public:
	System::Net::Sockets::TcpListener^ Listener;
	array<System::Byte>^ JpegBytes;
	System::String^ ExpectedAuthHeader;
	volatile bool StopFlag;
	System::Threading::Thread^ ServerThread;
	int Port;

	MockMjpegServer(array<System::Byte>^ jpeg, System::String^ expectedUserPass) {
		JpegBytes = jpeg;
		ExpectedAuthHeader = L"Basic " + Convert::ToBase64String(System::Text::Encoding::UTF8->GetBytes(expectedUserPass));
		StopFlag = false;
		Listener = gcnew System::Net::Sockets::TcpListener(System::Net::IPAddress::Loopback, 0);
		Listener->Start();
		Port = safe_cast<System::Net::IPEndPoint^>(Listener->LocalEndpoint)->Port;
		ServerThread = gcnew System::Threading::Thread(gcnew System::Threading::ThreadStart(this, &MockMjpegServer::Run));
		ServerThread->IsBackground = true;
		ServerThread->Start();
	}

	void Stop() {
		StopFlag = true;
		try { if (Listener != nullptr) Listener->Stop(); } catch (Exception^) {}
		if (ServerThread != nullptr && ServerThread->IsAlive) {
			ServerThread->Join(1000);
		}
	}

private:
	void HandleClient(Object^ state) {
		System::Net::Sockets::TcpClient^ client = safe_cast<System::Net::Sockets::TcpClient^>(state);
		try {
			client->ReceiveTimeout = 1500;
			client->SendTimeout = 1500;
			System::Net::Sockets::NetworkStream^ ns = client->GetStream();
			array<System::Byte>^ reqBuf = gcnew array<System::Byte>(2048);
			System::Text::StringBuilder^ reqBuilder = gcnew System::Text::StringBuilder();
			while (!StopFlag) {
				int n = ns->Read(reqBuf, 0, reqBuf->Length);
				if (n <= 0) break;
				reqBuilder->Append(System::Text::Encoding::ASCII->GetString(reqBuf, 0, n));
				if (reqBuilder->ToString()->Contains(L"\r\n\r\n") || reqBuilder->Length >= 4096) break;
			}
			System::String^ req = reqBuilder->ToString();
			if (!req->Contains(ExpectedAuthHeader)) {
				array<System::Byte>^ unauth = System::Text::Encoding::ASCII->GetBytes(
					L"HTTP/1.1 401 Unauthorized\r\nWWW-Authenticate: Basic realm=\"cam\"\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
				ns->Write(unauth, 0, unauth->Length);
				ns->Flush();
			}
			else {
				array<System::Byte>^ hdr = System::Text::Encoding::ASCII->GetBytes(
					L"HTTP/1.1 200 OK\r\nCache-Control: no-cache\r\nContent-Type: multipart/x-mixed-replace; boundary=uagframe\r\n\r\n");
				ns->Write(hdr, 0, hdr->Length);
				array<System::Byte>^ partHdr = System::Text::Encoding::ASCII->GetBytes(
					System::String::Format(L"--uagframe\r\nContent-Type: image/jpeg\r\nContent-Length: {0}\r\n\r\n", JpegBytes->Length));
				array<System::Byte>^ crlf = System::Text::Encoding::ASCII->GetBytes(L"\r\n");
				while (!StopFlag) {
					ns->Write(partHdr, 0, partHdr->Length);
					ns->Write(JpegBytes, 0, JpegBytes->Length);
					ns->Write(crlf, 0, crlf->Length);
					ns->Flush();
					System::Threading::Thread::Sleep(15);
				}
			}
		}
		catch (Exception^) {}
		finally {
			try { if (client != nullptr) client->Close(); } catch (Exception^) {}
		}
	}

	void Run() {
		while (!StopFlag) {
			System::Net::Sockets::TcpClient^ client = nullptr;
			try {
				client = Listener->AcceptTcpClient();
			}
			catch (Exception^) {
				break;
			}
			System::Threading::Thread^ worker = gcnew System::Threading::Thread(
				gcnew System::Threading::ParameterizedThreadStart(this, &MockMjpegServer::HandleClient));
			worker->IsBackground = true;
			worker->Start(client);
		}
	}
};

static int RunSelfTests() {
	int failed = 0;
	auto check = [&failed](bool cond, String^ name, String^ detail) {
		if (cond) {
			Console::WriteLine(L"[PASS] {0} ({1})", name, detail);
		}
		else {
			Console::WriteLine(L"[FAIL] {0} ({1})", name, detail);
			++failed;
		}
	};

	// 1. Test calcHsvHist on a synthetic blue shirt ROI
	cv::Mat blueShirt(120, 120, CV_8UC3, cv::Scalar(190, 95, 30)); // BGR blue
	cv::Mat refHist = UniformAnalysis::calcHsvHist(blueShirt);
	const double histSum = refHist.empty() ? 0.0 : cv::sum(refHist)[0];
	check(!refHist.empty() && refHist.rows == 30 && refHist.cols == 32 && refHist.type() == CV_32FC1 && std::abs(histSum - 1.0) < 1e-4,
		L"calcHsvHist dimensions & L1 normalization",
		String::Format(L"rows={0}, cols={1}, sum={2:F4}", refHist.rows, refHist.cols, histSum));

	// 2. Test calcTorsoHist & edge clamping
	cv::Mat scene(400, 600, CV_8UC3, cv::Scalar(20, 20, 20));
	cv::Rect personBox(200, 50, 120, 300);
	cv::Rect expectedTorso = UniformAnalysis::computeTorsoRect(scene.size(), personBox);
	scene(expectedTorso).setTo(cv::Scalar(190, 95, 30)); // Blue torso
	cv::Mat torsoHist = calcTorsoHist(scene, personBox);
	check(expectedTorso.x == 230 && expectedTorso.y == 110 && expectedTorso.width == 60 && expectedTorso.height == 90 && !torsoHist.empty(),
		L"calcTorsoHist 25%-75% W / 20%-50% H crop",
		String::Format(L"rect=({0},{1},{2},{3})", expectedTorso.x, expectedTorso.y, expectedTorso.width, expectedTorso.height));

	cv::Rect oobPerson(-40, -20, 120, 200);
	cv::Mat oobHist = calcTorsoHist(scene, oobPerson);
	check(!oobHist.empty(), L"calcTorsoHist out-of-bounds clamping", L"clamped safely without exception");

	// 3. Test uniformScore: identical, brightness-shifted (V-invariance), and mismatch
	AppState::get().refHist = refHist.clone();
	const double scoreIdentical = uniformScore(torsoHist);
	check(scoreIdentical > 0.99, L"uniformScore identical uniform", String::Format(L"score={0:F4}", scoreIdentical));

	cv::Mat darkerBlue(120, 120, CV_8UC3, cv::Scalar(115, 58, 18)); // Darker lighting same hue/sat
	const double scoreDarker = uniformScore(UniformAnalysis::calcHsvHist(darkerBlue));
	check(scoreDarker > 0.85, L"uniformScore lighting-shifted same uniform", String::Format(L"score={0:F4}", scoreDarker));

	cv::Mat redShirt(120, 120, CV_8UC3, cv::Scalar(35, 40, 210)); // BGR red
	const double scoreDifferent = uniformScore(UniformAnalysis::calcHsvHist(redShirt));
	check(scoreDifferent < 0.20, L"uniformScore different color shirt", String::Format(L"score={0:F4}", scoreDifferent));

	// 4. Test letterbox coordinate mapping (toImagePoint & toControlRect)
	cv::Point ptCenter = ImageUtils::toImagePoint(System::Drawing::Point(200, 200), System::Drawing::Size(400, 400), cv::Size(1600, 800));
	cv::Point ptTopLeft = ImageUtils::toImagePoint(System::Drawing::Point(0, 100), System::Drawing::Size(400, 400), cv::Size(1600, 800));
	cv::Point ptClamped = ImageUtils::toImagePoint(System::Drawing::Point(0, 10), System::Drawing::Size(400, 400), cv::Size(1600, 800));
	check(ptCenter.x == 800 && ptCenter.y == 400 && ptTopLeft.x == 0 && ptTopLeft.y == 0 && ptClamped.y == 0,
		L"toImagePoint Zoom letterbox mapping",
		String::Format(L"center=({0},{1}), tl=({2},{3}), clampedY={4}", ptCenter.x, ptCenter.y, ptTopLeft.x, ptTopLeft.y, ptClamped.y));

	// 5. Test MatToBitmap with odd width (stride safety)
	cv::Mat oddImg(91, 137, CV_8UC3, cv::Scalar(10, 120, 230));
	System::Drawing::Bitmap^ bmp = MatToBitmap(oddImg);
	bool bmpOk = (bmp != nullptr && bmp->Width == 137 && bmp->Height == 91);
	if (bmpOk) {
		System::Drawing::Color px = bmp->GetPixel(68, 45);
		bmpOk = (px.R == 230 && px.G == 120 && px.B == 10);
	}
	if (bmp != nullptr) delete bmp;
	check(bmpOk, L"MatToBitmap odd-width stride & BGR->RGB", L"137x91 pixel check");

	// 6. Test composite histogram preview rendering (Hue bars + Sat bar + 2D H-S heatmap)
	cv::Mat histVis = UniformAnalysis::renderCompositeHistPreview(refHist, 380, 218);
	cv::Mat histEmpty = UniformAnalysis::renderCompositeHistPreview(cv::Mat(), 380, 218);
	check(!histVis.empty() && histVis.cols == 380 && histVis.rows == 218 && !histEmpty.empty(),
		L"renderCompositeHistPreview (Hue + Sat + 2D Heatmap)",
		String::Format(L"size={0}x{1}", histVis.cols, histVis.rows));

	// 7. Test YAML persistence round-trip inside StartupPath
	String^ testYmlManaged = System::IO::Path::Combine(Application::StartupPath, L"_selftest_uniform_ref.yml");
	const std::string testYml = ImageUtils::ManagedToUtf8(testYmlManaged);
	const cv::Scalar savedMean(190, 95, 30);
	bool saved = UniformAnalysis::saveUniformReference(testYml, refHist, 0.72, savedMean);
	cv::Mat loadedHist;
	double loadedThreshold = 0.0;
	cv::Scalar loadedMean;
	bool loaded = UniformAnalysis::loadUniformReference(testYml, loadedHist, loadedThreshold, loadedMean);
	if (System::IO::File::Exists(testYmlManaged)) {
		System::IO::File::Delete(testYmlManaged);
	}
	const double roundTripScore = loaded ? UniformAnalysis::compareUniformHist(refHist, loadedHist) : 0.0;
	check(saved && loaded && std::abs(loadedThreshold - 0.72) < 1e-6 && roundTripScore > 0.9999 &&
		std::abs(loadedMean[0] - 190.0) < 1e-4,
		L"YAML uniform_ref.yml persistence round-trip",
		String::Format(L"threshold={0:F2}, histMatch={1:F4}", loadedThreshold, roundTripScore));

	// 8. Test STA ApartmentState (required for OpenFileDialog) & UniformSetupForm construction/disposal
	const bool isSta = (System::Threading::Thread::CurrentThread->GetApartmentState() ==
		System::Threading::ApartmentState::STA);
	check(isSta, L"Main thread STA apartment state", L"required for OpenFileDialog");

	bool formOk = false;
	try {
		UniformAccessGuard::UniformSetupForm^ form = gcnew UniformAccessGuard::UniformSetupForm();
		formOk = (form->Text == L"Uniform Setup");
		delete form;
	}
	catch (Exception^ ex) {
		Console::WriteLine(L"Form exception: {0}", ex->Message);
	}
	check(formOk, L"UniformSetupForm construction & disposal", L"WinForms UI ready");

	// 9. Test AlertSystem raiseAlert(): <5 frames no alert, reset on OK, out-of-zone ignored, >=5 triggers + evidence JPG
	{
		AppState::get().events.clear();
		AppState::get().alertFrames = 5;
		AlertSystem::resetState();
		AlertSystem::setSoundEnabled(false);
		AlertSystem::setCooldownSeconds(0.0);

		String^ testAlertDirManaged = System::IO::Path::Combine(Application::StartupPath, L"_selftest_alerts");
		AlertSystem::setEvidenceDirectory(ImageUtils::ManagedToUtf8(testAlertDirManaged));

		cv::Mat mockFrame(320, 480, CV_8UC3, cv::Scalar(200, 210, 220));
		PersonResult badInZone;
		badInZone.box = cv::Rect(120, 80, 80, 180);
		badInZone.foot = cv::Point(160, 260);
		badInZone.inZone = true;
		badInZone.uniformOk = false;
		badInZone.score = 0.31;

		PersonResult okInZone;
		okInZone.box = cv::Rect(240, 80, 80, 180);
		okInZone.foot = cv::Point(280, 260);
		okInZone.inZone = true;
		okInZone.uniformOk = true;
		okInZone.score = 0.85;

		PersonResult badOutZone;
		badOutZone.box = cv::Rect(20, 80, 80, 180);
		badOutZone.foot = cv::Point(60, 260);
		badOutZone.inZone = false;
		badOutZone.uniformOk = false;
		badOutZone.score = 0.18;

		// Out-of-zone violator for 6 frames must NOT alert (TC08)
		for (int i = 0; i < 6; ++i) {
			raiseAlert(mockFrame, std::vector<PersonResult>{ badOutZone });
		}
		check(AppState::get().events.empty() && AlertSystem::getConsecutiveBadFrames() == 0,
			L"raiseAlert ignores out-of-zone violator (TC08)",
			String::Format(L"events={0}", AppState::get().events.size()));

		// 3 bad frames + 1 authorized frame must reset counter and NOT alert
		std::vector<PersonResult> badFrameResults = { okInZone, badInZone };
		for (int i = 0; i < 3; ++i) {
			raiseAlert(mockFrame, badFrameResults);
		}
		raiseAlert(mockFrame, std::vector<PersonResult>{ okInZone });
		const int afterReset = AlertSystem::getConsecutiveBadFrames();
		for (int i = 0; i < 4; ++i) {
			raiseAlert(mockFrame, badFrameResults);
		}
		check(afterReset == 0 && AppState::get().events.empty() && AlertSystem::getConsecutiveBadFrames() == 4,
			L"raiseAlert flicker guard & reset before 5 frames",
			String::Format(L"afterReset={0}, consecutive={1}, events={2}", afterReset, AlertSystem::getConsecutiveBadFrames(), AppState::get().events.size()));

		// 5th consecutive bad frame MUST trigger alert + save evidence JPG + append AlertEvent (TC07)
		raiseAlert(mockFrame, badFrameResults);
		bool alertTriggered = (AppState::get().events.size() == 1);
		bool evidenceExists = false;
		if (alertTriggered) {
			const AlertEvent& ev = AppState::get().events[0];
			array<System::Byte>^ pathBytes = gcnew array<System::Byte>(static_cast<int>(ev.imagePath.size()));
			if (!ev.imagePath.empty()) {
				System::Runtime::InteropServices::Marshal::Copy(
					System::IntPtr(const_cast<char*>(ev.imagePath.data())), pathBytes, 0, static_cast<int>(ev.imagePath.size()));
				String^ managedImgPath = System::Text::Encoding::UTF8->GetString(pathBytes);
				evidenceExists = System::IO::File::Exists(managedImgPath);
			}
			alertTriggered = (ev.peopleInZone == 2 && std::abs(ev.score - 0.31) < 1e-6 && !ev.time.empty());
		}
		check(alertTriggered && evidenceExists,
			L"raiseAlert triggers on 5th bad frame & saves evidence JPG (TC07)",
			String::Format(L"events={0}, evidenceExists={1}", AppState::get().events.size(), evidenceExists));

		// 10. Test CSV export with UTF-8 BOM for Excel (TC10)
		String^ testCsvManaged = System::IO::Path::Combine(testAlertDirManaged, L"_selftest_alerts.csv");
		const bool csvSaved = AlertSystem::exportEventsToCsv(ImageUtils::ManagedToUtf8(testCsvManaged), AppState::get().events);
		bool csvValid = false;
		if (csvSaved && System::IO::File::Exists(testCsvManaged)) {
			array<System::Byte>^ rawBytes = System::IO::File::ReadAllBytes(testCsvManaged);
			const bool hasBom = (rawBytes->Length >= 3 && rawBytes[0] == 0xEF && rawBytes[1] == 0xBB && rawBytes[2] == 0xBF);
			String^ csvText = System::IO::File::ReadAllText(testCsvManaged, System::Text::Encoding::UTF8);
			csvValid = hasBom && csvText->Contains(L"0.31") && csvText->Contains(L"\u0E43\u0E2A\u0E48\u0E1C\u0E34\u0E14");
		}
		check(csvValid, L"CSV export with UTF-8 BOM & Thai status (TC10)", L"Excel-compatible UTF-8 BOM verified");

		// 11. Test stats line chart rendering (empty & populated)
		cv::Mat chartPopulated = AlertSystem::renderStatsChart(AlertSystem::getPeopleHistory(), AppState::get().events, 404, 184);
		cv::Mat chartEmpty = AlertSystem::renderStatsChart(std::vector<AlertSystem::PeopleSample>(), std::vector<AlertEvent>(), 404, 184);
		check(!chartPopulated.empty() && chartPopulated.cols == 404 && chartPopulated.rows == 184 && !chartEmpty.empty(),
			L"renderStatsChart (populated & empty states)",
			String::Format(L"size={0}x{1}", chartPopulated.cols, chartPopulated.rows));

		// 12. Test AlertLogForm construction, Thai UI string integrity, RefreshLog, & disposal
		bool alertFormOk = false;
		try {
			UniformAccessGuard::AlertLogForm^ alertForm = gcnew UniformAccessGuard::AlertLogForm();
			alertForm->RefreshLog(true);
			alertFormOk = (alertForm->Text == L"Alert Log & Statistics");
			delete alertForm;
		}
		catch (Exception^ ex) {
			Console::WriteLine(L"AlertLogForm exception: {0}", ex->Message);
		}
		check(alertFormOk, L"AlertLogForm construction, RefreshLog & disposal", L"Form 3 UI ready");

		// 13. Test end-to-end Form 2 -> AppState -> Form 3 raiseAlert() pipeline
		AlertSystem::clearAllLogs();
		AlertSystem::setSoundEnabled(false);
		AlertSystem::setCooldownSeconds(0.0);
		AppState::get().refHist = refHist.clone(); // Blue uniform reference from Form 2
		AppState::get().threshold = 0.60;

		cv::Mat wrongPersonImg(300, 200, CV_8UC3, cv::Scalar(35, 40, 210)); // Red shirt
		cv::Rect fullPerson(0, 0, wrongPersonImg.cols, wrongPersonImg.rows);
		const double f2Score = uniformScore(calcTorsoHist(wrongPersonImg, fullPerson));
		PersonResult f2Result;
		f2Result.box = fullPerson;
		f2Result.foot = cv::Point(100, 299);
		f2Result.inZone = true;
		f2Result.uniformOk = (f2Score >= AppState::get().threshold);
		f2Result.score = f2Score;
		for (int f = 0; f < AppState::get().alertFrames; ++f) {
			raiseAlert(wrongPersonImg, std::vector<PersonResult>{ f2Result });
		}
		const auto snapEvents = AlertSystem::getEventsSnapshot();
		const bool f2ToF3Ok = (!f2Result.uniformOk && snapEvents.size() == 1 &&
			std::abs(snapEvents[0].score - f2Score) < 1e-6);
		check(f2ToF3Ok,
			L"End-to-end Form 2 (uniformScore) -> Form 3 (raiseAlert) pipeline",
			String::Format(L"score={0:F4}, loggedEvents={1}", f2Score, snapEvents.size()));

		// 14. Test history version keeps advancing past 120-sample cap (prevents stats/chart freeze)
		AlertSystem::clearAllLogs();
		for (int i = 0; i < 120; ++i) {
			AlertSystem::recordPeopleSample("10:00:00", 2, false);
		}
		const auto verAt120 = AlertSystem::getHistoryVersion();
		AlertSystem::recordPeopleSample("10:02:01", 9, false);
		const auto verAt121 = AlertSystem::getHistoryVersion();
		const int peakPeople = AlertSystem::getMaxPeopleInZone(AlertSystem::getEventsSnapshot());
		check(AlertSystem::getPeopleHistory().size() == 120 && verAt121 > verAt120 && peakPeople == 9,
			L"AlertSystem history version advances past 120-sample cap",
			String::Format(L"v120={0}, v121={1}, maxPeople={2}", verAt120, verAt121, peakPeople));

		// 15. Test saveEvidenceImage handles CV_32FC3 & tiny frames without throwing
		String^ floatImgPath = System::IO::Path::Combine(testAlertDirManaged, L"_selftest_float.jpg");
		cv::Mat floatFrame(64, 64, CV_32FC3, cv::Scalar(0.2f, 0.5f, 0.8f));
		cv::Mat tinyFrame(8, 12, CV_8UC3, cv::Scalar(15, 25, 35));
		String^ tinyImgPath = System::IO::Path::Combine(testAlertDirManaged, L"_selftest_tiny.jpg");
		const bool floatSaved = AlertSystem::saveEvidenceImage(floatFrame, ImageUtils::ManagedToUtf8(floatImgPath), "2026-12-16 01:00:00", 1, 0.30);
		const bool tinySaved = AlertSystem::saveEvidenceImage(tinyFrame, ImageUtils::ManagedToUtf8(tinyImgPath), "2026-12-16 01:00:00", 1, 0.30);
		check(floatSaved && tinySaved && System::IO::File::Exists(floatImgPath) && System::IO::File::Exists(tinyImgPath),
			L"saveEvidenceImage handles CV_32FC3 and tiny frames safely",
			String::Format(L"float={0}, tiny={1}", floatSaved, tinySaved));

		// 16. Test Thai folder & Thai filename round-trip for evidence image and CSV
		String^ thaiSubDir = System::IO::Path::Combine(testAlertDirManaged, L"\u0E42\u0E1F\u0E25\u0E40\u0E14\u0E2D\u0E23\u0E4C_\u0E17\u0E14\u0E2A\u0E2D\u0E1A");
		AlertSystem::setEvidenceDirectory(ImageUtils::ManagedToUtf8(thaiSubDir));
		AlertSystem::clearAllLogs();
		for (int f = 0; f < 5; ++f) {
			raiseAlert(mockFrame, badFrameResults);
		}
		String^ thaiCsvPath = System::IO::Path::Combine(thaiSubDir, L"\u0E23\u0E32\u0E22\u0E07\u0E32\u0E19.csv");
		const auto thaiEvents = AlertSystem::getEventsSnapshot();
		const bool thaiCsvOk = AlertSystem::exportEventsToCsv(ImageUtils::ManagedToUtf8(thaiCsvPath), thaiEvents);
		bool thaiImgOk = false;
		if (!thaiEvents.empty() && !thaiEvents[0].imagePath.empty()) {
			const std::string& p = thaiEvents[0].imagePath;
			array<System::Byte>^ pb = gcnew array<System::Byte>(static_cast<int>(p.size()));
			System::Runtime::InteropServices::Marshal::Copy(System::IntPtr(const_cast<char*>(p.data())), pb, 0, static_cast<int>(p.size()));
			String^ mp = System::Text::Encoding::UTF8->GetString(pb);
			thaiImgOk = !ImageUtils::LoadImageUnicode(mp).empty();
		}
		check(thaiImgOk && thaiCsvOk && System::IO::File::Exists(thaiCsvPath),
			L"Thai folder & filename round-trip (Evidence JPG + CSV)",
			String::Format(L"img={0}, csv={1}", thaiImgOk, thaiCsvOk));

		// 17. Test default evidence directory resolves to absolute path next to executable
		AlertSystem::setEvidenceDirectory("");
		const std::string resolvedDefaultDir = AlertSystem::getEvidenceDirectory();
		check(resolvedDefaultDir.size() > 8 && resolvedDefaultDir.find("alerts") != std::string::npos &&
			(resolvedDefaultDir.find(":\\") != std::string::npos || resolvedDefaultDir.find(":/") != std::string::npos),
			L"Default evidence directory resolves to absolute exe-relative path",
			L"Form 1 safe even before AlertLogForm opens");

		// 18. Test AlertLogForm layout non-overlap at MinimumSize & CurrentCell sync
		bool layoutAndGridOk = false;
		try {
			UniformAccessGuard::AlertLogForm^ alertForm = gcnew UniformAccessGuard::AlertLogForm();
			alertForm->CreateControl();
			alertForm->Size = alertForm->MinimumSize;
			alertForm->PerformLayout();
			auto bf = System::Reflection::BindingFlags::NonPublic | System::Reflection::BindingFlags::Instance;
			CheckBox^ chkSound = safe_cast<CheckBox^>(alertForm->GetType()->GetField(L"chkSound", bf)->GetValue(alertForm));
			Button^ btnSim = safe_cast<Button^>(alertForm->GetType()->GetField(L"btnSimulate", bf)->GetValue(alertForm));
			DataGridView^ dgv = safe_cast<DataGridView^>(alertForm->GetType()->GetField(L"dgvAlerts", bf)->GetValue(alertForm));

			AlertSystem::clearAllLogs();
			for (int i = 0; i < 6; ++i) {
				AlertEvent ev;
				ev.time = "10:00:0" + std::to_string(i);
				ev.peopleInZone = 1;
				ev.score = 0.25;
				AppState::get().events.push_back(ev);
			}
			alertForm->RefreshLog(true);
			const bool noOverlap = !chkSound->Bounds.IntersectsWith(btnSim->Bounds);
			const bool curCellSynced = (dgv->SelectedRows->Count == 1 && dgv->SelectedRows[0]->Index == 5 &&
				dgv->CurrentCell != nullptr && dgv->CurrentCell->RowIndex == 5);
			layoutAndGridOk = noOverlap && curCellSynced;
			delete alertForm;
		}
		catch (Exception^ ex) {
			Console::WriteLine(L"AlertLogForm layout test exception: {0}", ex->Message);
		}
		check(layoutAndGridOk, L"AlertLogForm MinimumSize non-overlap & DataGridView CurrentCell sync", L"layout & keyboard nav verified");

		// Clean up temporary self-test artifacts
		AlertSystem::clearAllLogs();
		AlertSystem::setEvidenceDirectory("");
		AlertSystem::setSoundEnabled(true);
		AlertSystem::setCooldownSeconds(2.0);
		if (System::IO::Directory::Exists(testAlertDirManaged)) {
			System::IO::Directory::Delete(testAlertDirManaged, true);
		}
	}

	// 9. Test auto-locate shirt ROI (findBestUniformRoi) on off-center shirt + decoy + mismatch
	{
		// Case A: Matching blue shirt in bottom-left + red decoy in center -> must snap to bottom-left blue shirt
		cv::Mat testScene(400, 600, CV_8UC3, cv::Scalar(35, 35, 35));
		cv::rectangle(testScene, cv::Rect(220, 120, 150, 150), cv::Scalar(35, 40, 210), cv::FILLED); // Red decoy at center
		cv::rectangle(testScene, cv::Rect(30, 210, 130, 150), cv::Scalar(190, 95, 30), cv::FILLED);  // Blue uniform at bottom-left
		bool foundMatch = false;
		cv::Rect autoRoi = UniformAnalysis::findBestUniformRoi(testScene, refHist, &foundMatch);
		const double autoScore = UniformAnalysis::compareUniformHist(refHist, UniformAnalysis::calcHsvHist(testScene(autoRoi)));
		check(foundMatch && autoRoi.x < 100 && autoRoi.y > 180 && autoScore > 0.90,
			L"findBestUniformRoi tracks off-center shirt & ignores center decoy",
			String::Format(L"found={0}, roi=({1},{2},{3},{4}), score={5:F4}",
				foundMatch, autoRoi.x, autoRoi.y, autoRoi.width, autoRoi.height, autoScore));

		// Case B: Only wrong-color red shirt -> must not falsely match
		cv::Mat wrongScene(400, 600, CV_8UC3, cv::Scalar(35, 35, 35));
		cv::rectangle(wrongScene, cv::Rect(220, 120, 150, 150), cv::Scalar(35, 40, 210), cv::FILLED);
		bool foundWrong = true;
		cv::Rect wrongRoi = UniformAnalysis::findBestUniformRoi(wrongScene, refHist, &foundWrong);
		const double wrongScore = UniformAnalysis::compareUniformHist(refHist, UniformAnalysis::calcHsvHist(wrongScene(wrongRoi)));
		check(!foundWrong && wrongScore < 0.20,
			L"findBestUniformRoi rejects non-matching shirt & falls back cleanly",
			String::Format(L"found={0}, score={1:F4}", foundWrong, wrongScore));
	}

	// 10. Form 1 (Monitor): inZone() polygon test, evaluatePeople() rules, YOLOv8n detection, form construction
	{
		AppState::get().zone = { cv::Point(100, 100), cv::Point(300, 100), cv::Point(300, 300), cv::Point(100, 300) };
		const bool zoneOk = inZone(cv::Point(200, 200)) && !inZone(cv::Point(50, 200)) && inZone(cv::Point(100, 200));
		AppState::get().zone = { cv::Point(0, 0), cv::Point(10, 10) };
		const bool tooFewOk = !inZone(cv::Point(5, 5));
		check(zoneOk && tooFewOk, L"Form 1 inZone() pointPolygonTest (inside / outside / edge / <3 pts)", L"zone logic verified");

		cv::Mat scene(400, 600, CV_8UC3, cv::Scalar(20, 20, 20));
		const cv::Rect inside(150, 20, 100, 260), outside(450, 20, 100, 260); // feet at y=280
		scene(UniformAnalysis::computeTorsoRect(scene.size(), inside)).setTo(cv::Scalar(35, 40, 210)); // red shirt
		AppState::get().zone = { cv::Point(100, 200), cv::Point(350, 200), cv::Point(350, 390), cv::Point(100, 390) };
		const cv::Mat savedRef = AppState::get().refHist.clone();
		AppState::get().refHist = UniformAnalysis::calcHsvHist(cv::Mat(80, 80, CV_8UC3, cv::Scalar(190, 95, 30))); // blue reference
		std::vector<PersonResult> res = MonitorVision::evaluatePeople(scene, { inside, outside }, true);
		const bool evalOk = res.size() == 2 && res[0].inZone && !res[0].uniformOk && res[0].score < 0.2 &&
			!res[1].inZone && res[1].uniformOk && res[0].foot == cv::Point(200, 280);
		std::vector<PersonResult> noRef = MonitorVision::evaluatePeople(scene, { inside }, false);
		const bool noRefOk = noRef.size() == 1 && noRef[0].inZone && noRef[0].uniformOk;
		check(evalOk && noRefOk, L"Form 1 evaluatePeople() zone + uniform score + no-reference guard",
			String::Format(L"inZoneScore={0:F3}", res.empty() ? -1.0 : res[0].score));

		cv::Mat canvas = scene.clone();
		MonitorVision::OverlayOptions opt;
		opt.hasReference = true;
		MonitorVision::drawOverlay(canvas, res, opt);
		check(cv::norm(canvas, scene, cv::NORM_L1) > 0, L"Form 1 drawOverlay() draws zone + boxes", L"canvas changed");
		AppState::get().refHist = savedRef;
		AppState::get().zone.clear();

		String^ modelPath = System::IO::Path::Combine(Application::StartupPath, L"yolov8n.onnx");
		String^ peoplePath = System::IO::Path::Combine(Application::StartupPath, L"selftest_people.jpg");
		if (System::IO::File::Exists(modelPath) && System::IO::File::Exists(peoplePath)) {
			array<Byte>^ bytes = System::IO::File::ReadAllBytes(modelPath);
			std::vector<unsigned char> buf(static_cast<size_t>(bytes->Length));
			System::Runtime::InteropServices::Marshal::Copy(bytes, 0, IntPtr(buf.data()), bytes->Length);
			std::string err;
			const bool loaded = MonitorVision::loadModel(buf, err);
			const std::vector<cv::Rect> people = loaded ? detectPeople(ImageUtils::LoadImageUnicode(peoplePath)) : std::vector<cv::Rect>();
			check(loaded && !people.empty(), L"Form 1 detectPeople() YOLOv8n on selftest_people.jpg",
				String::Format(L"people={0}, {1:0} ms", people.size(), MonitorVision::lastInferenceMs()));
		}
		else {
			Console::WriteLine(L"[SKIP] Form 1 detectPeople() (put yolov8n.onnx + selftest_people.jpg next to the .exe)");
		}

		bool monitorOk = false;
		try {
			UniformAccessGuard::MonitorForm^ monitor = gcnew UniformAccessGuard::MonitorForm();
			monitorOk = monitor->Text->Contains(L"Monitor");
			delete monitor;
		}
		catch (Exception^ ex) {
			Console::WriteLine(L"MonitorForm exception: {0}", ex->Message);
		}
		check(monitorOk, L"MonitorForm construction & disposal", L"Form 1 UI ready");
	}

	// 11. CameraManager (URL validation/masking, DPAPI encryption, YAML Thai-path persistence, USB enumeration, CameraSelectForm UI)
	{
		std::string err;
		const bool validOk =
			CameraManager::validateIpUrl("rtsp://192.168.1.10:554/stream1", err) &&
			CameraManager::validateIpUrl("http://192.168.1.20:8080/video", err) &&
			!CameraManager::validateIpUrl("", err) &&
			!CameraManager::validateIpUrl("ftp://192.168.1.10/cam", err) &&
			!CameraManager::validateIpUrl("rtsp:///nohost", err) &&
			!CameraManager::validateIpUrl("rtsp://192.168.1.10/bad space", err);

		const std::string eff = CameraManager::buildEffectiveUrl("rtsp://192.168.1.10:554/stream1", "admin", "p@ss:w/rd#1");
		const std::string masked = CameraManager::maskUrlCredentials(eff);
		const std::string stripped = CameraManager::stripUrlPassword("rtsp://user:topsecret@10.0.0.5:554/h264");
		CameraManager::CameraConfig ipCfg;
		ipCfg.kind = CameraManager::CameraKind::Ip;
		ipCfg.ipUrl = "rtsp://admin:supersecret@192.168.1.50:554/main";
		const std::string desc = CameraManager::describeCamera(ipCfg);
		const bool urlOpsOk =
			validOk &&
			eff == "rtsp://admin:p%40ss%3Aw%2Frd%231@192.168.1.10:554/stream1" &&
			masked == "rtsp://admin:***@192.168.1.10:554/stream1" &&
			stripped == "rtsp://user@10.0.0.5:554/h264" &&
			desc.find("supersecret") == std::string::npos &&
			desc.find("***") != std::string::npos;
		check(urlOpsOk, L"CameraManager IP URL validation, percent-encoding & password masking",
			ImageUtils::Utf8ToManaged(masked));

		// DPAPI round-trip (ASCII + Thai UTF-8 password) & invalid token rejection
		const std::string rawSecret = "P@ss!#\xE0\xB8\xA3\xE0\xB8\xAB\xE0\xB8\xB1\xE0\xB8\xAA"; // "P@ss!#รหัส"
		const std::string encSecret = CameraManager::protectSecret(rawSecret);
		const std::string decSecret = CameraManager::unprotectSecret(encSecret);
		const std::string badDec = CameraManager::unprotectSecret("dpapi:NOT_VALID_BASE64!!!");
		const bool dpapiOk =
			encSecret.rfind("dpapi:", 0) == 0 &&
			encSecret.find("P@ss") == std::string::npos &&
			decSecret == rawSecret &&
			badDec.empty();
		check(dpapiOk, L"CameraManager Windows DPAPI encrypt/decrypt round-trip",
			String::Format(L"encLen={0}", encSecret.size()));

		// YAML config persistence round-trip inside Thai subfolder (checks no plaintext password on disk)
		String^ camTestDir = System::IO::Path::Combine(Application::StartupPath, L"_selftest_\u0E01\u0E25\u0E49\u0E2D\u0E07");
		System::IO::Directory::CreateDirectory(camTestDir);
		String^ camYmlManaged = System::IO::Path::Combine(camTestDir, L"camera_config.yml");
		const std::string camYmlPath = ImageUtils::ManagedToUtf8(camYmlManaged);

		CameraManager::CameraSettings toSave;
		toSave.lastCamera.kind = CameraManager::CameraKind::Ip;
		toSave.lastCamera.usbIndex = 1;
		toSave.lastCamera.usbDeviceName = "OBS Virtual Camera";
		toSave.lastCamera.usbResolution = CameraManager::UsbResolution::Fhd1080p;
		toSave.lastCamera.ipName = "\xE0\xB8\x9B\xE0\xB8\xA3\xE0\xB8\xB0\xE0\xB8\x95\xE0\xB8\xB9\xE0\xB8\xAB\xE0\xB8\x99\xE0\xB9\x89\xE0\xB8\xB2"; // ประตูหน้า
		toSave.lastCamera.ipUrl = "rtsp://192.168.1.10:554/stream1";
		toSave.lastCamera.ipUsername = "guard";
		toSave.lastCamera.ipPassword = "MySecretPassword99!";
		toSave.lastCamera.ipRememberPassword = true;
		toSave.lastCamera.rtspTransport = CameraManager::RtspTransport::Tcp;

		CameraManager::IpCameraPreset p1;
		p1.name = toSave.lastCamera.ipName;
		p1.url = "rtsp://192.168.1.10:554/stream1";
		p1.username = "guard";
		p1.password = "MySecretPassword99!";
		p1.rememberPassword = true;
		p1.transport = CameraManager::RtspTransport::Tcp;

		CameraManager::IpCameraPreset p2;
		p2.name = "Phone IP Webcam";
		p2.url = "http://phone:DontSaveMe@192.168.1.25:8080/video";
		p2.username = "phone";
		p2.password = "DontSaveMe";
		p2.rememberPassword = false;
		p2.transport = CameraManager::RtspTransport::Auto;

		toSave.presets.push_back(p1);
		toSave.presets.push_back(p2);

		const bool camSaved = CameraManager::saveSettingsToFile(camYmlPath, toSave);
		String^ rawDiskText = (camSaved && System::IO::File::Exists(camYmlManaged))
			? System::IO::File::ReadAllText(camYmlManaged, System::Text::Encoding::UTF8)
			: String::Empty;
		CameraManager::CameraSettings loadedCfg;
		const bool camLoaded = CameraManager::loadSettingsFromFile(camYmlPath, loadedCfg);
		if (System::IO::Directory::Exists(camTestDir)) {
			System::IO::Directory::Delete(camTestDir, true);
		}

		const bool yamlRoundTripOk =
			camSaved && camLoaded &&
			!rawDiskText->Contains(L"MySecretPassword99!") &&
			!rawDiskText->Contains(L"DontSaveMe") &&
			loadedCfg.lastCamera.kind == CameraManager::CameraKind::Ip &&
			loadedCfg.lastCamera.usbResolution == CameraManager::UsbResolution::Fhd1080p &&
			loadedCfg.lastCamera.ipName == p1.name &&
			loadedCfg.lastCamera.ipPassword == "MySecretPassword99!" &&
			loadedCfg.presets.size() == 2 &&
			loadedCfg.presets[0].password == "MySecretPassword99!" &&
			loadedCfg.presets[1].password.empty() &&
			loadedCfg.presets[1].url.find("DontSaveMe") == std::string::npos;
		check(yamlRoundTripOk, L"CameraManager camera_config.yml Thai-path & DPAPI persistence",
			String::Format(L"presets={0}, noPlaintextOnDisk={1}", loadedCfg.presets.size(),
				!rawDiskText->Contains(L"MySecretPassword99!") && !rawDiskText->Contains(L"DontSaveMe")));

		// Enumerate USB / Virtual cameras on this machine
		const auto usbList = CameraManager::enumerateUsbCameras();
		String^ usbSummary = usbList.empty()
			? L"0 devices"
			: String::Format(L"{0} device(s), first={1}", usbList.size(), ImageUtils::Utf8ToManaged(usbList[0].displayName));
		check(true, L"CameraManager enumerateUsbCameras() (MF + DirectShow)", usbSummary);

		// CameraSelectForm construction, mode switch, layout non-overlap & disposal
		bool camDlgOk = false;
		try {
			UniformAccessGuard::CameraSelectForm^ dlg = gcnew UniformAccessGuard::CameraSelectForm();
			dlg->CreateControl();
			dlg->PerformLayout();
			auto checkNoOverlap = [](Control^ container) -> bool {
				for (int i = 0; i < container->Controls->Count; ++i) {
					Control^ a = container->Controls[i];
					if (!a->Visible) continue;
					for (int j = i + 1; j < container->Controls->Count; ++j) {
						Control^ b = container->Controls[j];
						if (!b->Visible) continue;
						if (a->Bounds.IntersectsWith(b->Bounds)) return false;
					}
				}
				return true;
			};
			auto bf = System::Reflection::BindingFlags::NonPublic | System::Reflection::BindingFlags::Instance;
			Panel^ pnlBody = safe_cast<Panel^>(dlg->GetType()->GetField(L"pnlBody", bf)->GetValue(dlg));
			Panel^ pnlUsb = safe_cast<Panel^>(dlg->GetType()->GetField(L"pnlUsb", bf)->GetValue(dlg));
			Panel^ pnlIp = safe_cast<Panel^>(dlg->GetType()->GetField(L"pnlIp", bf)->GetValue(dlg));

			dlg->SelectModeForTest(false);
			const bool usbLayoutOk = checkNoOverlap(pnlBody) && checkNoOverlap(pnlUsb);
			dlg->SelectModeForTest(true);
			const bool ipLayoutOk = checkNoOverlap(pnlBody) && checkNoOverlap(pnlIp);
			camDlgOk = usbLayoutOk && ipLayoutOk;
			delete dlg;
		}
		catch (Exception^ ex) {
			Console::WriteLine(L"CameraSelectForm exception: {0}", ex->Message);
		}
		check(camDlgOk, L"CameraSelectForm construction, USB/IP switch & layout non-overlap", L"Dialog UI verified");

		// Live loopback IP Camera (HTTP MJPEG + Basic Auth) end-to-end test: openCamera, LiveFrameGrabber, AsyncCameraOpener & 401 reject
		{
			cv::Mat synth(240, 320, CV_8UC3, cv::Scalar(40, 140, 220));
			std::vector<uchar> jpgVec;
			cv::imencode(".jpg", synth, jpgVec);
			array<System::Byte>^ jpgManaged = gcnew array<System::Byte>(static_cast<int>(jpgVec.size()));
			System::Runtime::InteropServices::Marshal::Copy(IntPtr(jpgVec.data()), jpgManaged, 0, static_cast<int>(jpgVec.size()));

			MockMjpegServer^ srv = gcnew MockMjpegServer(jpgManaged, L"admin:pass@123");
			try {
				CameraManager::CameraConfig okCfg;
				okCfg.kind = CameraManager::CameraKind::Ip;
				okCfg.ipUrl = "http://127.0.0.1:" + std::to_string(srv->Port) + "/video";
				okCfg.ipUsername = "admin";
				okCfg.ipPassword = "pass@123";
				okCfg.timeoutMs = 4000;

				// Test AsyncCameraOpener (Connect mode) + LiveFrameGrabber
				CameraManager::AsyncCameraOpener opener;
				opener.start(okCfg, true);
				cv::VideoCapture liveCap;
				CameraManager::CameraOpenResult openRes;
				CameraManager::CameraConfig outCfg;
				bool wasConnect = false;
				bool polled = false;
				for (int i = 0; i < 100; ++i) {
					if (opener.pollResult(liveCap, openRes, outCfg, wasConnect)) {
						polled = true;
						break;
					}
					System::Threading::Thread::Sleep(40);
				}

				bool grabberOk = false;
				if (polled && openRes.ok && liveCap.isOpened()) {
					CameraManager::LiveFrameGrabber grabber;
					grabber.start(&liveCap, openRes.firstFrame);
					unsigned long long seq = 0;
					bool lost = false;
					cv::Mat latest;
					for (int i = 0; i < 40; ++i) {
						if (grabber.fetchLatest(latest, seq, lost) && seq >= 2 && !latest.empty()) {
							grabberOk = (latest.cols == 320 && latest.rows == 240);
							break;
						}
						System::Threading::Thread::Sleep(20);
					}
					grabber.stop();
					liveCap.release();
				}

				// Test wrong password gets rejected cleanly
				CameraManager::CameraConfig badCfg = okCfg;
				badCfg.ipPassword = "wrong";
				cv::VideoCapture badCap;
				CameraManager::CameraOpenResult badRes;
				const bool badOpened = CameraManager::openCamera(badCap, badCfg, badRes);
				if (badCap.isOpened()) badCap.release();

				const bool ipE2eOk =
					polled && wasConnect && openRes.ok &&
					openRes.firstFrame.cols == 320 && openRes.firstFrame.rows == 240 &&
					openRes.backend == "FFMPEG/HTTP" &&
					grabberOk && !badOpened;
				check(ipE2eOk, L"Live IP Camera HTTP MJPEG (Basic Auth + AsyncCameraOpener + LiveFrameGrabber + 401 reject)",
					String::Format(L"backend={0}, size={1}x{2}, grabber={3}, badAuthRejected={4}",
						ImageUtils::Utf8ToManaged(openRes.backend), openRes.firstFrame.cols, openRes.firstFrame.rows,
						grabberOk, !badOpened));
			}
			finally {
				srv->Stop();
			}
		}
	}

	Console::WriteLine(L"Self-test complete: {0} failed.", failed);
	return (failed == 0) ? 0 : 1;
}

static int RunEvalDir(String^ dirPath) {
	if (!System::IO::Directory::Exists(dirPath)) {
		Console::WriteLine(L"Directory not found: {0}", dirPath);
		return 1;
	}
	array<String^>^ files = System::IO::Directory::GetFiles(dirPath, L"*.jpg");
	Array::Sort(files);
	if (files->Length == 0) {
		Console::WriteLine(L"No JPG files found.");
		return 1;
	}

	// Load first image as Reference, simulate user dragging ROI on the navy shirt chest
	cv::Mat refImg = ImageUtils::LoadImageUnicode(files[0]);
	if (refImg.empty()) {
		Console::WriteLine(L"Failed to load ref image.");
		return 1;
	}
	// Realistic chest ROI on WIN_20261215_21_43_17_Pro.jpg (center chest of the navy shirt)
	cv::Rect refRoi(
		static_cast<int>(refImg.cols * 0.38),
		static_cast<int>(refImg.rows * 0.40),
		static_cast<int>(refImg.cols * 0.24),
		static_cast<int>(refImg.rows * 0.35));
	refRoi &= cv::Rect(0, 0, refImg.cols, refImg.rows);
	cv::Mat refHist = UniformAnalysis::calcHsvHist(refImg(refRoi));
	cv::Scalar refHsv = UniformAnalysis::calcMeanHsv(refImg(refRoi));
	Console::WriteLine(L"REF: {0} ({1}x{2}) refRoi=({3},{4},{5},{6}) meanHSV=({7:F1},{8:F1},{9:F1})",
		System::IO::Path::GetFileName(files[0]), refImg.cols, refImg.rows,
		refRoi.x, refRoi.y, refRoi.width, refRoi.height,
		refHsv[0], refHsv[1], refHsv[2]);

	for (int i = 0; i < files->Length; ++i) {
		cv::Mat img = ImageUtils::LoadImageUnicode(files[i]);
		if (img.empty()) continue;
		bool found = false;
		cv::Rect roi = UniformAnalysis::findBestUniformRoi(img, refHist, &found);
		cv::Mat h = UniformAnalysis::calcHsvHist(img(roi));
		double score = UniformAnalysis::compareUniformHist(refHist, h);
		cv::Scalar hsv = UniformAnalysis::calcMeanHsv(img(roi));

		// Also inspect actual chest center patch of each photo (x=42..58%, y=48..75%)
		cv::Rect chest(
			static_cast<int>(img.cols * 0.42),
			static_cast<int>(img.rows * 0.48),
			static_cast<int>(img.cols * 0.16),
			static_cast<int>(img.rows * 0.27));
		cv::Mat chHist = UniformAnalysis::calcHsvHist(img(chest));
		double chScore = UniformAnalysis::compareUniformHist(refHist, chHist);
		cv::Scalar chHsv = UniformAnalysis::calcMeanHsv(img(chest));

		Console::WriteLine(L"[{0,2}] {1} | auto: found={2,-5} roi=({3,4},{4,4},{5,4},{6,4}) sc={7:F3} | chest: sc={8:F3} HSV=({9:F1},{10:F1},{11:F1})",
			i + 1, System::IO::Path::GetFileName(files[i]), found,
			roi.x, roi.y, roi.width, roi.height, score,
			chScore, chHsv[0], chHsv[1], chHsv[2]);
	}
	return 0;
}

int __stdcall WinMain(struct HINSTANCE__*, struct HINSTANCE__*, char*, int) {
	array<String^>^ args = Environment::GetCommandLineArgs();
	if (args != nullptr && args->Length > 1 && args[1] == L"--self-test") {
		return RunSelfTests();
	}
	if (args != nullptr && args->Length > 2 && args[1] == L"--eval-dir") {
		return RunEvalDir(args[2]);
	}

	Application::EnableVisualStyles();
	Application::SetCompatibleTextRenderingDefault(false);
	UniformAccessGuard::AlertLogForm::EnsureAudioBridgeRegistered();

	if (args != nullptr && args->Length > 1) {
		if (args[1] == L"--uniform-setup") {
			UniformAccessGuard::UniformSetupForm setupForm;
			Application::Run(%setupForm);
			return 0;
		}
		if (args[1] == L"--alert-log") {
			UniformAccessGuard::AlertLogForm alertForm;
			Application::Run(%alertForm);
			return 0;
		}
		if (args[1] == L"--monitor-snapshot" && args->Length > 2) {
			// Renders Form 1 to PNG for visual review: --monitor-snapshot out.png [image.jpg]
			UniformAccessGuard::MonitorForm monitorForm;
			monitorForm.Show();
			Application::DoEvents();
			if (args->Length > 3) {
				const cv::Size sz = ImageUtils::LoadImageUnicode(args[3]).size(); // demo zone: lower-middle half of the image
				AppState::get().zone = { cv::Point(sz.width / 4, sz.height / 2), cv::Point(sz.width * 3 / 4, sz.height / 2),
					cv::Point(sz.width * 3 / 4, sz.height - 1), cv::Point(sz.width / 4, sz.height - 1) };
				monitorForm.LoadStillForTest(args[3]);
			}
			Application::DoEvents();
			monitorForm.SaveSnapshot(args[2]);
			return 0;
		}
		if (args[1] == L"--camera-dialog-snapshot" && args->Length > 2) {
			// Renders CameraSelectForm (USB tab, and optionally IP tab) to PNG for visual review.
			UniformAccessGuard::CameraSelectForm camDlg;
			camDlg.Show();
			camDlg.SelectModeForTest(false);
			Application::DoEvents();
			camDlg.SaveSnapshot(args[2]);
			if (args->Length > 3) {
				camDlg.SelectModeForTest(true);
				Application::DoEvents();
				camDlg.SaveSnapshot(args[3]);
			}
			return 0;
		}
		if (args[1] == L"--bench-camera") {
			// Real WinForms message-loop benchmark for Form 1 live camera pipeline: --bench-camera [seconds]
			double durationSec = 4.0;
			if (args->Length > 2) {
				double parsed = 0.0;
				if (Double::TryParse(args[2], parsed) && parsed >= 1.0 && parsed <= 30.0) {
					durationSec = parsed;
				}
			}
			AlertSystem::setSoundEnabled(false);
			UniformAccessGuard::MonitorForm monitorForm;
			monitorForm.Show();
			Application::DoEvents();
			AppState::get().zone = {
				cv::Point(200, 180), cv::Point(1080, 180),
				cv::Point(1080, 680), cv::Point(200, 680)
			};
			if (!monitorForm.StartCameraForTest()) {
				Console::WriteLine(L"[FAIL] --bench-camera: could not open webcam #0");
				return 1;
			}
			System::Diagnostics::Stopwatch^ sw = System::Diagnostics::Stopwatch::StartNew();
			Timer^ stopTimer = gcnew Timer();
			stopTimer->Interval = static_cast<int>(durationSec * 1000.0);
			BenchStopper^ stopper = gcnew BenchStopper();
			stopper->Target = %monitorForm;
			stopper->TimerObj = stopTimer;
			stopper->Watch = sw;
			stopper->ElapsedSec = 0.0;
			stopTimer->Tick += gcnew EventHandler(stopper, &BenchStopper::OnTick);
			stopTimer->Start();
			Application::Run(%monitorForm);
			const double elapsed = (stopper->ElapsedSec > 0.0) ? stopper->ElapsedSec : sw->Elapsed.TotalSeconds;
			const unsigned long long frames = monitorForm.RenderedFrames();
			const unsigned long long dets = monitorForm.CompletedDetections();
			const double rollingFps = monitorForm.CurrentFps();
			const double detFps = monitorForm.CurrentDetFps();
			const double yoloMs = MonitorVision::lastInferenceMs();
			delete stopTimer;
			const double avgFps = (elapsed > 0.0) ? (static_cast<double>(frames) / elapsed) : 0.0;
			Console::WriteLine(L"BENCH_CAMERA elapsed={0:F2}s frames={1} avgFPS={2:F2} rollingFPS={3:F2} dets={4} detFPS={5:F2} yoloMs={6:F1}",
				elapsed, frames, avgFps, rollingFps, dets, detFps, yoloMs);
			return (rollingFps >= 29.0 || avgFps >= 29.0) ? 0 : 1;
		}
		if (args[1] == L"--monitor") {
			UniformAccessGuard::MonitorForm monitorForm;
			Application::Run(%monitorForm);
			return 0;
		}
	}

	// Form 1 (Monitor) is the main window; Form 2 / Form 3 open from its sidebar.
	UniformAccessGuard::MonitorForm monitorForm;
	Application::Run(%monitorForm);
	return 0;
}
