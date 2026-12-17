#include "MonitorForm.h"
#include "UniformSetupForm.h"
#include "AlertLogForm.h"
#include "CameraSelectForm.h"
#include "AlertSystem.h"
#include "AppState.h"
#include "UniformAnalysis.h"
#include "ImageUtils.h"
#include "MonitorVision.h"
#include "ShirtFeatures.h"
#include "CameraManager.h"

#pragma managed(push, off)
#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/videoio.hpp>
#include <opencv2/core/utils/logger.hpp>
#include <algorithm>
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
		const cv::Rect inside(150, 20, 100, 260), outside(450, 20, 100, 260), outsideOk(330, 20, 100, 170); // feet y=280 / 190
		scene(UniformAnalysis::computeTorsoRect(scene.size(), inside)).setTo(cv::Scalar(35, 40, 210)); // red shirt
		scene(UniformAnalysis::computeTorsoRect(scene.size(), outsideOk)).setTo(cv::Scalar(190, 95, 30)); // blue (= reference) shirt
		AppState::get().zone = { cv::Point(100, 200), cv::Point(350, 200), cv::Point(350, 390), cv::Point(100, 390) };
		const cv::Mat savedRef = AppState::get().refHist.clone();
		AppState::get().refHist = UniformAnalysis::calcHsvHist(cv::Mat(80, 80, CV_8UC3, cv::Scalar(190, 95, 30))); // blue reference
		std::vector<PersonResult> res = MonitorVision::evaluatePeople(scene, { inside, outside, outsideOk }, true);
		// Shirts outside the zone are scored too (wrong + right), but stay outside the zone so they never alert.
		const bool evalOk = res.size() == 3 && res[0].inZone && !res[0].uniformOk && res[0].score < 0.2 &&
			!res[1].inZone && !res[1].uniformOk && res[1].score < 0.2 &&
			!res[2].inZone && res[2].uniformOk && res[0].foot == cv::Point(200, 280);
		std::vector<PersonResult> noRef = MonitorVision::evaluatePeople(scene, { inside }, false);
		const bool noRefOk = noRef.size() == 1 && noRef[0].inZone && noRef[0].uniformOk;
		// Seated / close-up person whose box is cut by the bottom edge: zone test uses the body centre (200,300).
		// Box stops 8 px short of the 400 px edge (typical YOLO output); standing person (inside) keeps the feet point.
		std::vector<PersonResult> seated = MonitorVision::evaluatePeople(scene, { cv::Rect(150, 200, 100, 192) }, false);
		const bool seatedOk = seated.size() == 1 && seated[0].inZone && seated[0].foot == cv::Point(200, 296) &&
			res[0].foot == cv::Point(200, 280);
		const cv::Rect seatedBox(150, 200, 100, 192);
		const cv::Rect seatedTorso = UniformAnalysis::computeTorsoRect(scene.size(), MonitorVision::torsoProbeBox(scene.size(), seatedBox));
		const cv::Rect standingTorso = UniformAnalysis::computeTorsoRect(scene.size(), MonitorVision::torsoProbeBox(scene.size(), inside));
		const bool torsoOk = seatedTorso.y >= seatedBox.y + seatedBox.height / 2 && seatedTorso.br().y <= seatedBox.br().y &&
			standingTorso == UniformAnalysis::computeTorsoRect(scene.size(), inside); // full-body boxes unchanged
		check(seatedOk && torsoOk, L"Form 1 close-up person: zone uses body centre, shirt crop moves below the face",
			String::Format(L"seatedTorso y={0}..{1} of box {2}..{3}", seatedTorso.y, seatedTorso.br().y, seatedBox.y, seatedBox.br().y));
		check(evalOk && noRefOk, L"Form 1 evaluatePeople() scores shirts in AND out of the zone + no-reference guard",
			String::Format(L"inZone={0:F3} outWrong={1:F3} outOk={2:F3}", res.size() > 0 ? res[0].score : -1.0,
				res.size() > 1 ? res[1].score : -1.0, res.size() > 2 ? res[2].score : -1.0));

		{
			// Person tracker: stable IDs while people move, majority-vote smoothing, unique zone entries counted once.
			MonitorVision::PersonTracker tracker;
			auto person = [](int x, bool inZoneFlag, bool ok) {
				PersonResult pr;
				pr.box = cv::Rect(x, 50, 80, 200);
				pr.inZone = inZoneFlag;
				pr.uniformOk = ok;
				return pr;
			};
			std::vector<PersonResult> f1 = { person(100, true, true), person(400, false, true) };
			tracker.update(f1);
			std::vector<PersonResult> f2 = { person(410, false, true), person(110, true, false) }; // order swapped + moved
			tracker.update(f2);
			const bool idsStable = f1[0].trackId == f2[1].trackId && f1[1].trackId == f2[0].trackId && f1[0].trackId != f1[1].trackId;
			const bool smoothed = f2[1].uniformOk; // one bad vote after one good vote: not flipped yet (no flicker)
			std::vector<PersonResult> f3 = { person(120, true, false) };
			tracker.update(f3);
			const bool flipped = !f3[0].uniformOk; // 2 of 3 votes bad: now reported wrong
			std::vector<PersonResult> f4 = { person(130, false, false), person(600, true, true) }; // same person left, new person entered
			tracker.update(f4);
			const bool uniqueOk = tracker.uniqueZoneEntries() == 2 && f4[1].trackId != f1[0].trackId && f4[0].trackId == f1[0].trackId;
			check(idsStable && smoothed && flipped && uniqueOk, L"Person tracker: stable IDs, vote smoothing, unique zone entries",
				String::Format(L"ids {0},{1} -> {2},{3}; uniqueZoneEntries={4}", f1[0].trackId, f1[1].trackId, f2[1].trackId, f2[0].trackId,
					tracker.uniqueZoneEntries()));

			// Evidence anonymization: head area changes, shirt area and the input image stay untouched.
			cv::Mat canvas(400, 400, CV_8UC3);
			cv::randu(canvas, cv::Scalar::all(0), cv::Scalar::all(255));
			const cv::Mat before = canvas.clone();
			PersonResult who;
			who.box = cv::Rect(100, 20, 160, 360);
			const cv::Mat anon = MonitorVision::anonymizeForEvidence(canvas, { who });
			const cv::Rect torso = UniformAnalysis::computeTorsoRect(canvas.size(), who.box);
			const cv::Rect headArea(140, 25, 80, 40);
			const bool anonOk = cv::norm(anon(headArea), before(headArea), cv::NORM_L1) > 0 &&
				cv::norm(anon(torso), before(torso), cv::NORM_L1) == 0 && cv::norm(canvas, before, cv::NORM_L1) == 0;
			check(anonOk, L"Alert evidence: heads pixelated (PDPA), shirt area and live view untouched", L"anonymization verified");
		}

		{
			// Camera view flip: marked pixel at (0,0) of a 4x3 frame must land in the right corner for each mode.
			cv::Mat src(3, 4, CV_8UC1, cv::Scalar(0));
			src.at<unsigned char>(0, 0) = 255;
			auto cornerAfter = [&](bool h, bool v) {
				MonitorVision::setFlip(h, v);
				cv::Mat f = src; // shares src's buffer: applyFlip must not modify it in place
				MonitorVision::applyFlip(f);
				cv::Point at;
				cv::minMaxLoc(f, nullptr, nullptr, nullptr, &at);
				return at;
			};
			const bool flipOk = cornerAfter(false, false) == cv::Point(0, 0) && cornerAfter(true, false) == cv::Point(3, 0) &&
				cornerAfter(false, true) == cv::Point(0, 2) && cornerAfter(true, true) == cv::Point(3, 2) &&
				src.at<unsigned char>(0, 0) == 255;
			MonitorVision::setFlip(false, false);
			check(flipOk, L"Camera flip: none / left-right / upside-down / both, shared frames untouched", L"flip verified");
		}

		{
			// Distinctive shirt features: logo / printed text (ORB + homography) and fabric pattern (LBP).
			cv::RNG rng(7);
			auto makeShirt = [&](int logo, bool stripes) {
				cv::Mat img(260, 300, CV_8UC3, cv::Scalar(160, 90, 40));
				if (stripes) for (int y = 0; y < img.rows; y += 18) img(cv::Rect(0, y, img.cols, std::min(8, img.rows - y))).setTo(cv::Scalar(80, 45, 20));
				if (logo == 1) {
					cv::circle(img, cv::Point(150, 120), 55, cv::Scalar(255, 255, 255), 4, cv::LINE_AA);
					cv::putText(img, "PSU", cv::Point(95, 135), cv::FONT_HERSHEY_DUPLEX, 1.6, cv::Scalar(255, 255, 255), 3, cv::LINE_AA);
					cv::putText(img, "ENGINEERING", cv::Point(70, 205), cv::FONT_HERSHEY_SIMPLEX, 0.7, cv::Scalar(255, 255, 255), 2, cv::LINE_AA);
				}
				else if (logo == 2) {
					cv::rectangle(img, cv::Rect(100, 80, 100, 80), cv::Scalar(255, 255, 255), 4);
					cv::putText(img, "NIKE", cv::Point(90, 205), cv::FONT_HERSHEY_TRIPLEX, 1.2, cv::Scalar(255, 255, 255), 2, cv::LINE_AA);
				}
				cv::GaussianBlur(img, img, cv::Size(3, 3), 0);
				cv::Mat noise(img.size(), CV_16SC3);
				rng.fill(noise, cv::RNG::NORMAL, 0, 6);
				cv::Mat out;
				img.convertTo(out, CV_16SC3);
				out += noise;
				out.convertTo(out, CV_8UC3);
				return out;
			};
			auto warp = [](const cv::Mat& img, double scale, double angle, double bright) {
				cv::Mat out;
				cv::warpAffine(img, out, cv::getRotationMatrix2D(cv::Point2f(img.cols / 2.0f, img.rows / 2.0f), angle, scale),
					img.size(), cv::INTER_LINEAR, cv::BORDER_REPLICATE);
				out.convertTo(out, -1, bright, 0);
				return out;
			};
			ShirtFeatures::Reference logoRef, plainRef, stripeRef;
			ShirtFeatures::buildReference(makeShirt(1, false), logoRef);
			ShirtFeatures::buildReference(makeShirt(0, false), plainRef);
			ShirtFeatures::buildReference(makeShirt(0, true), stripeRef);
			const ShirtFeatures::Match nearM = ShirtFeatures::compare(logoRef, warp(makeShirt(1, false), 0.9, 5, 1.1));
			const ShirtFeatures::Match farM = ShirtFeatures::compare(logoRef, warp(makeShirt(1, false), 0.5, 10, 0.8));
			const ShirtFeatures::Match otherM = ShirtFeatures::compare(logoRef, warp(makeShirt(2, false), 0.9, 5, 1.0));
			const ShirtFeatures::Match plainM = ShirtFeatures::compare(logoRef, warp(makeShirt(0, false), 0.9, 0, 1.0));
			check(logoRef.hasLogo() && !plainRef.hasLogo() && nearM.logoFound && farM.logoFound && !otherM.logoFound && !plainM.logoFound,
				L"Shirt logo/text matching: same logo found (near, far+rotated+darker), other logo / plain rejected",
				String::Format(L"refKps={0} plainKps={1} near={2} far={3} other={4} plain={5}", logoRef.keypoints.size(),
					plainRef.keypoints.size(), nearM.inliers, farM.inliers, otherM.inliers, plainM.inliers));

			const double plainVsPlain = ShirtFeatures::compare(plainRef, warp(makeShirt(0, false), 0.8, 3, 1.0)).patternScore;
			const double plainVsStripes = ShirtFeatures::compare(plainRef, warp(makeShirt(0, true), 0.8, 3, 1.0)).patternScore;
			const double stripesVsStripes = ShirtFeatures::compare(stripeRef, warp(makeShirt(0, true), 0.8, 3, 1.0)).patternScore;
			const double stripesVsPlain = ShirtFeatures::compare(stripeRef, warp(makeShirt(0, false), 0.8, 3, 1.0)).patternScore;
			const double thr = ShirtFeatures::Settings().patternThreshold;
			check(plainVsPlain >= thr && stripesVsStripes >= thr && plainVsStripes < thr && stripesVsPlain < thr,
				L"Shirt fabric pattern (LBP): same pattern passes, plain vs stripes rejected",
				String::Format(L"plain/plain={0:F2} stripe/stripe={1:F2} plain/stripe={2:F2} stripe/plain={3:F2} thr={4:F2}",
					plainVsPlain, stripesVsStripes, plainVsStripes, stripesVsPlain, thr));

			// Persistence round trip through a Unicode (Thai) file name.
			String^ featPath = System::IO::Path::Combine(System::IO::Path::GetTempPath(), L"ทดสอบ_features.yml");
			ShirtFeatures::Settings saveS;
			saveS.requirePattern = true;
			ShirtFeatures::Reference loadedRef;
			ShirtFeatures::Settings loadedS;
			const bool ioOk = ShirtFeatures::save(ImageUtils::ManagedToUtf8(featPath), logoRef, saveS) &&
				ShirtFeatures::load(ImageUtils::ManagedToUtf8(featPath), loadedRef, loadedS) &&
				loadedRef.keypoints.size() == logoRef.keypoints.size() && loadedS.requirePattern &&
				ShirtFeatures::compare(loadedRef, warp(makeShirt(1, false), 0.9, 5, 1.1)).logoFound;
			try { System::IO::File::Delete(featPath); } catch (Exception^) {}
			check(ioOk, L"uniform_features.yml save/load round trip (Thai path)", L"features persisted");

			// End-to-end: a person whose shirt colour matches but logo is missing is flagged when logo is required.
			cv::Mat frame(480, 640, CV_8UC3, cv::Scalar(30, 30, 30));
			const cv::Rect person(170, 20, 300, 700 - 260);
			const cv::Rect torso = UniformAnalysis::computeTorsoRect(frame.size(), person);
			cv::Mat shirtOk, shirtNoLogo;
			cv::resize(makeShirt(1, false), shirtOk, torso.size());
			cv::resize(makeShirt(0, false), shirtNoLogo, torso.size());
			const cv::Mat savedHist = AppState::get().refHist.clone();
			const ShirtFeatures::Reference savedShared = ShirtFeatures::shared();
			AppState::get().refHist = UniformAnalysis::calcHsvHist(makeShirt(1, false));
			ShirtFeatures::buildReference(makeShirt(1, false), ShirtFeatures::shared());
			ShirtFeatures::settings().requireLogo = true;
			shirtOk.copyTo(frame(torso));
			const std::vector<PersonResult> okRes = MonitorVision::evaluatePeople(frame, { person }, true);
			shirtNoLogo.copyTo(frame(torso));
			const std::vector<PersonResult> badRes = MonitorVision::evaluatePeople(frame, { person }, true);
			AppState::get().refHist = savedHist;
			ShirtFeatures::shared() = savedShared;
			check(okRes.size() == 1 && okRes[0].uniformOk && okRes[0].logoFound &&
				badRes.size() == 1 && !badRes[0].uniformOk && badRes[0].logoChecked && !badRes[0].logoFound,
				L"Monitor: same-colour shirt without the logo is flagged (logo rule)",
				String::Format(L"withLogo ok={0} inliers={1} | noLogo ok={2} colour={3:F2}",
					okRes.empty() ? false : okRes[0].uniformOk, okRes.empty() ? 0 : okRes[0].logoInliers,
					badRes.empty() ? true : badRes[0].uniformOk, badRes.empty() ? 0.0 : badRes[0].score));
		}

		{
			// Webcam picker type tags: OBS / software filters are virtual, laptop names are built-in, others USB.
			CameraManager::UsbCameraDevice obs, sw, laptop, usb;
			obs.displayName = "OBS Virtual Camera";
			obs.devicePath = "@device:sw:{860BB310-5D01-11D0-BD3B-00A0C911CE86}\\{A3FCE0F5-3493-419F-958A-ABA1250EC20B}";
			sw.displayName = "Some Filter";
			laptop.displayName = "Integrated Camera";
			laptop.devicePath = "\\\\?\\usb#vid_04f2&pid_b6d9&mi_00#6&aaaa&0&0000#{e5323777-f976-4f5b-9b55-b94699c46e44}\\global";
			usb.displayName = "USB2.0 HD UVC WebCam";
			usb.devicePath = "\\\\?\\usb#vid_ffff&pid_ffff&mi_00#9&nothere&0&0000#{e5323777-f976-4f5b-9b55-b94699c46e44}\\global";
			using CameraManager::UsbCameraType;
			const bool typesOk = CameraManager::classifyCamera(obs) == UsbCameraType::Virtual &&
				CameraManager::classifyCamera(sw) == UsbCameraType::Virtual &&
				CameraManager::classifyCamera(laptop) == UsbCameraType::BuiltIn &&
				CameraManager::classifyCamera(usb) == UsbCameraType::Usb;
			check(typesOk, L"Webcam picker classifies OBS virtual / laptop built-in / USB cameras", L"type tags verified");
		}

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

		// YOLOv8n-seg: same people, now with body outlines that sit inside their boxes and cover a body-like share.
		String^ segPath = System::IO::Path::Combine(Application::StartupPath, L"yolov8n-seg.onnx");
		if (System::IO::File::Exists(segPath) && System::IO::File::Exists(peoplePath)) {
			array<Byte>^ bytes = System::IO::File::ReadAllBytes(segPath);
			std::vector<unsigned char> buf(static_cast<size_t>(bytes->Length));
			System::Runtime::InteropServices::Marshal::Copy(bytes, 0, IntPtr(buf.data()), bytes->Length);
			std::string err;
			const bool loaded = MonitorVision::loadModel(buf, err) && MonitorVision::isSegModel();
			const cv::Mat img = ImageUtils::LoadImageUnicode(peoplePath);
			std::vector<MonitorVision::Silhouette> sils;
			const std::vector<cv::Rect> people = loaded ? MonitorVision::detectPeopleWithMasks(img, &sils) : std::vector<cv::Rect>();
			int good = 0;
			String^ fills = L"";
			for (size_t i = 0; i < people.size() && i < sils.size(); ++i) {
				cv::Mat m = cv::Mat::zeros(img.size(), CV_8U);
				cv::drawContours(m, sils[i], -1, cv::Scalar(255), cv::FILLED);
				const double fill = static_cast<double>(cv::countNonZero(m(people[i]))) / people[i].area();
				const bool inside = cv::countNonZero(m) == cv::countNonZero(m(people[i]));
				if (fill > 0.25 && fill < 0.9 && inside) ++good;
				fills += String::Format(L"{0:F2} ", fill);
			}
			check(loaded && people.size() >= 3 && good == static_cast<int>(people.size()),
				L"YOLOv8n-seg body masks on selftest_people.jpg (outline inside box, 25-90% of box)",
				String::Format(L"people={0} goodMasks={1} fill={2}{3:0} ms", people.size(), good, fills, MonitorVision::lastInferenceMs()));
		}
		else {
			Console::WriteLine(L"[SKIP] YOLOv8n-seg masks (put yolov8n-seg.onnx + selftest_people.jpg next to the .exe)");
		}

		// YOLOv8n-pose: shirt box between the shoulders and hips of the standing people (upper half of the box).
		String^ posePath = System::IO::Path::Combine(Application::StartupPath, L"yolov8n-pose.onnx");
		if (System::IO::File::Exists(posePath) && System::IO::File::Exists(peoplePath)) {
			array<Byte>^ bytes = System::IO::File::ReadAllBytes(posePath);
			std::vector<unsigned char> buf(static_cast<size_t>(bytes->Length));
			System::Runtime::InteropServices::Marshal::Copy(bytes, 0, IntPtr(buf.data()), bytes->Length);
			std::string err;
			const bool loaded = MonitorVision::loadPoseModel(buf, err);
			const cv::Mat img = ImageUtils::LoadImageUnicode(peoplePath);
			std::vector<MonitorVision::Silhouette> sils;
			std::vector<cv::Rect> torsos;
			const std::vector<cv::Rect> people = loaded ? MonitorVision::detectPeopleWithMasks(img, &sils, &torsos) : std::vector<cv::Rect>();
			int onChest = 0;
			for (size_t i = 0; i < people.size() && i < torsos.size(); ++i) {
				const cv::Rect& b = people[i];
				const cv::Rect& t = torsos[i];
				if (t.area() > 0 && t.y > b.y + b.height / 10 && t.br().y < b.y + b.height * 2 / 3 && t.width < b.width) ++onChest;
			}
			check(loaded && onChest >= 2, L"YOLOv8n-pose shirt box: between shoulders and hips on the real photo",
				String::Format(L"people={0} shirtBoxesOnChest={1} pose {2:0} ms", people.size(), onChest, MonitorVision::lastPoseMs()));
		}
		else {
			Console::WriteLine(L"[SKIP] YOLOv8n-pose (put yolov8n-pose.onnx + selftest_people.jpg next to the .exe)");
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

	// ---- Zone contact: ANY part of the body touching the zone = in zone ----
	{
		const std::vector<cv::Point> savedZone = AppState::get().zone;
		AppState::get().zone = { cv::Point(300, 300), cv::Point(600, 300), cv::Point(600, 470), cv::Point(300, 470) };
		const cv::Rect box(100, 100, 190, 360);                       // box itself ends 10 px before the zone
		const MonitorVision::Silhouette armOut = { { cv::Point(150, 110), cv::Point(240, 110), cv::Point(240, 300),
			cv::Point(245, 300), cv::Point(245, 290), cv::Point(289, 290), cv::Point(289, 312), cv::Point(240, 312),
			cv::Point(240, 455), cv::Point(150, 455) } };            // body, hand reaching to x=289 (still outside)
		double f1 = 0.0, f2 = 0.0, f3 = 0.0, f4 = 0.0;
		const bool outside = !MonitorVision::touchesZone(box, armOut, AppState::get().zone, f1);
		const cv::Rect box2(100, 100, 205, 360);                      // hand now reaches x=304: 5 px into the zone
		MonitorVision::Silhouette armIn = armOut;
		for (cv::Point& p : armIn[0]) if (p.x == 289) p.x = 304;
		const bool fingertip = MonitorVision::touchesZone(box2, armIn, AppState::get().zone, f2);
		const bool boxOnly = MonitorVision::touchesZone(cv::Rect(100, 100, 203, 360), {}, AppState::get().zone, f3); // 3 px of box inside
		const bool edge = MonitorVision::touchesZone(cv::Rect(100, 100, 201, 360), {}, AppState::get().zone, f4);   // last box column = zone edge
		check(outside && fingertip && boxOnly && edge && f2 > 0.0 && f2 < 0.05,
			L"Zone contact: fingertip 5 px into the zone = IN, box on the zone edge = IN, 11 px away = OUT",
			String::Format(L"away={0} fingertip={1} (overlap {2:P1}) box1px={3} edge={4}", !outside, fingertip, f2, boxOnly, edge));
		AppState::get().zone = savedZone;
	}

	// ---- Shirt box from the body mask + steady display ----
	{
		const cv::Size frame(1280, 720);
		// Standing person with one arm raised above the head.
		const cv::Rect standBox(400, 100, 200, 500);
		cv::Mat stand = cv::Mat::zeros(standBox.size(), CV_8U);
		cv::circle(stand, cv::Point(100, 40), 30, cv::Scalar(255), cv::FILLED);           // head
		cv::rectangle(stand, cv::Rect(50, 75, 100, 185), cv::Scalar(255), cv::FILLED);    // trunk (shirt)
		cv::rectangle(stand, cv::Rect(60, 260, 30, 240), cv::Scalar(255), cv::FILLED);    // legs
		cv::rectangle(stand, cv::Rect(110, 260, 30, 240), cv::Scalar(255), cv::FILLED);
		cv::rectangle(stand, cv::Rect(150, 0, 20, 150), cv::Scalar(255), cv::FILLED);     // raised arm
		const cv::Rect t1 = MonitorVision::torsoFromMask(stand, standBox, frame);
		const cv::Point c1 = (t1.tl() + t1.br()) / 2 - standBox.tl();
		const bool standOk = c1.x > 60 && c1.x < 140 && c1.y > 90 && c1.y < 250 && t1.width >= 50;
		// Close-up: head + shoulders, body cut by the bottom edge of the frame.
		const cv::Rect closeBox(500, 200, 300, 520);
		cv::Mat close = cv::Mat::zeros(closeBox.size(), CV_8U);
		cv::circle(close, cv::Point(150, 90), 70, cv::Scalar(255), cv::FILLED);
		cv::rectangle(close, cv::Rect(10, 170, 280, 350), cv::Scalar(255), cv::FILLED);
		const cv::Rect t2 = MonitorVision::torsoFromMask(close, closeBox, frame);
		const cv::Point c2 = (t2.tl() + t2.br()) / 2 - closeBox.tl();
		const bool closeOk = c2.y > 200 && c2.x > 100 && c2.x < 200 && t2.br().y <= frame.height;
		check(standOk && closeOk, L"Shirt box from body mask: on the trunk (raised arm ignored), close-up = below the head",
			String::Format(L"standing centre=({0},{1}) w={2} | close-up centre=({3},{4})", c1.x, c1.y, t1.width, c2.x, c2.y));

		// Keypoints: shoulders (300,200)-(400,200), hips (310,400)-(390,400) -> box between them; no shoulders -> empty.
		std::vector<cv::Point3f> kp(17, cv::Point3f(0, 0, 0));
		kp[5] = cv::Point3f(300, 200, 0.9f); kp[6] = cv::Point3f(400, 200, 0.9f);
		kp[11] = cv::Point3f(310, 400, 0.9f); kp[12] = cv::Point3f(390, 400, 0.9f);
		const cv::Rect kt = MonitorVision::torsoFromKeypoints(kp, frame);
		kp[11].z = kp[12].z = 0.1f; // hips out of view (close-up): one shoulder-width down
		const cv::Rect kc = MonitorVision::torsoFromKeypoints(kp, frame);
		kp[5].z = 0.2f;
		const cv::Rect kn = MonitorVision::torsoFromKeypoints(kp, frame);
		const bool kpOk = kt.x > 300 && kt.br().x < 400 && kt.y > 200 && kt.br().y < 400 &&
			kc.y > 200 && kc.br().y <= 200 + 110 && kn.area() == 0;
		check(kpOk, L"Shirt box from shoulders/hips (and shoulders only for close-ups)",
			String::Format(L"full=({0},{1},{2}x{3}) closeUp=({4},{5},{6}x{7}) noShoulders={8}",
				kt.x, kt.y, kt.width, kt.height, kc.x, kc.y, kc.width, kc.height, kn.area()));

		// Head bent to the camera (close-up, pose finds no shoulders): shirt "not visible", never a wrong-uniform verdict.
		if (MonitorVision::isPoseLoaded()) {
			const cv::Mat savedRef = AppState::get().refHist.clone();
			AppState::get().refHist = UniformAnalysis::calcHsvHist(cv::Mat(40, 40, CV_8UC3, cv::Scalar(190, 95, 30)));
			cv::Mat hairFrame(720, 1280, CV_8UC3, cv::Scalar(20, 20, 25));
			const std::vector<cv::Rect> b = { cv::Rect(500, 200, 300, 520) };
			const std::vector<cv::Rect> noHint = { cv::Rect() };
			const std::vector<PersonResult> hr = MonitorVision::evaluatePeople(hairFrame, b, true, nullptr, &noHint);
			AppState::get().refHist = savedRef;
			check(hr.size() == 1 && !hr[0].shirtVisible && hr[0].uniformOk,
				L"Close-up without visible shoulders: shirt marked not visible, no wrong-uniform verdict",
				String::Format(L"shirtVisible={0} uniformOk={1}", hr.empty() ? true : hr[0].shirtVisible, hr.empty() ? false : hr[0].uniformOk));
		}

		// Jittery detections of one person: the shirt box shown on screen moves much less.
		MonitorVision::PersonTracker tracker;
		cv::RNG rng(3);
		double rawVar = 0.0, shownVar = 0.0;
		const int n = 60;
		for (int i = 0; i < n; ++i) {
			PersonResult pr;
			pr.box = cv::Rect(400 + rng.uniform(-6, 7), 100 + rng.uniform(-6, 7), 200, 500);
			pr.torsoRect = cv::Rect(450 + rng.uniform(-10, 11), 180 + rng.uniform(-10, 11), 100, 100);
			pr.score = 0.7 + rng.uniform(-0.1, 0.1);
			const double rawX = pr.torsoRect.x - 450.0;
			std::vector<PersonResult> res = { pr };
			tracker.update(res);
			if (i >= 10) { rawVar += rawX * rawX; shownVar += (res[0].torsoRect.x - 450.0) * (res[0].torsoRect.x - 450.0); }
		}
		const double rawStd = std::sqrt(rawVar / (n - 10)), shownStd = std::sqrt(shownVar / (n - 10));
		check(shownStd < 0.7 * rawStd, L"Shirt box on screen is steadied per person (moving average by #id)",
			String::Format(L"raw jitter {0:F1} px -> shown {1:F1} px", rawStd, shownStd));
	}

	// ---- Shirt colour under different lighting (same shirt must pass, different shirt must fail) ----
	{
		auto shirt = [](cv::Scalar bgr) {
			cv::Mat m(120, 90, CV_8UC3, bgr);
			cv::Mat noise(m.size(), CV_8UC3);
			cv::randn(noise, cv::Scalar::all(0), cv::Scalar::all(6));
			m += noise;
			cv::rectangle(m, cv::Rect(10, 70, 70, 6), bgr * 0.6, cv::FILLED); // fold shadow
			return m;
		};
		auto relight = [](const cv::Mat& m, double gain, double warm) { // brighter/dimmer + warmer/cooler light
			std::vector<cv::Mat> ch;
			cv::split(m, ch);
			ch[0].convertTo(ch[0], -1, gain / warm, 0);
			ch[1].convertTo(ch[1], -1, gain, 0);
			ch[2].convertTo(ch[2], -1, gain * warm, 0);
			cv::Mat out;
			cv::merge(ch, out);
			return out;
		};
		const cv::Scalar black(28, 26, 30), white(225, 228, 230), grey(128, 128, 128), blue(170, 80, 25),
			navy(90, 40, 15), red(40, 40, 200), green(60, 150, 40);
		const double thr = 0.6;
		const std::vector<std::pair<double, double>> lights = { {0.55, 1.0}, {1.6, 1.0}, {1.0, 1.08}, {0.7, 0.93}, {1.4, 1.06}, {1.0, 1.12} };
		double worstSame = 1.0, bestDiff = 0.0;
		String^ worstSameName = L"";
		String^ bestDiffName = L"";
		const std::vector<std::pair<const wchar_t*, cv::Scalar>> shirts = {
			{ L"black", black }, { L"white", white }, { L"grey", grey }, { L"blue", blue }, { L"navy", navy }, { L"red", red }, { L"green", green } };
		// Pairs a camera cannot tell apart once the light changes 0.55x-1.6x (white in shade looks grey, navy in
		// light looks blue): documented limit, not asserted.
		auto ambiguous = [](const wchar_t* a, const wchar_t* b) {
			const std::wstring x(a), y(b);
			return (x == L"grey" && (y == L"white" || y == L"black")) || (y == L"grey" && (x == L"white" || x == L"black")) ||
				(x == L"blue" && y == L"navy") || (x == L"navy" && y == L"blue");
		};
		for (const auto& refShirt : shirts) {
			const ShirtFeatures::Colour ref = ShirtFeatures::colourSignature(shirt(refShirt.second));
			for (const auto& l : lights) {
				const double same = ShirtFeatures::colourSimilarity(ref, ShirtFeatures::colourSignature(relight(shirt(refShirt.second), l.first, l.second)));
				if (same < worstSame) { worstSame = same; worstSameName = String::Format(L"{0} x{1}/{2}", gcnew String(refShirt.first), l.first, l.second); }
			}
			for (const auto& other : shirts) {
				if (other.first == refShirt.first || ambiguous(refShirt.first, other.first)) continue;
				const double diff = ShirtFeatures::colourSimilarity(ref, ShirtFeatures::colourSignature(shirt(other.second)));
				if (diff > bestDiff) { bestDiff = diff; bestDiffName = String::Format(L"{0} vs {1}", gcnew String(refShirt.first), gcnew String(other.first)); }
			}
		}
		check(worstSame >= thr && bestDiff < thr,
			L"Shirt colour vs lighting: same shirt passes under 0.55x-1.6x / warm / cool light, other colours fail",
			String::Format(L"worst same={0:F2} ({1}) | best different={2:F2} ({3}) | thr={4:F2}", worstSame, worstSameName, bestDiff, bestDiffName, thr));

		// Old uniform_ref.yml (mean colour only): the black shirt still passes in every light, white / blue fail.
		const ShirtFeatures::Colour fromMean = ShirtFeatures::colourFromMeanBgr(cv::Scalar(34, 33, 36)); // Johan's saved black shirt
		double meanWorst = 1.0;
		for (const auto& l : lights) meanWorst = std::min(meanWorst, ShirtFeatures::colourSimilarity(fromMean, ShirtFeatures::colourSignature(relight(shirt(black), l.first, l.second))));
		const double meanVsWhite = ShirtFeatures::colourSimilarity(fromMean, ShirtFeatures::colourSignature(shirt(white)));
		const double meanVsBlue = ShirtFeatures::colourSimilarity(fromMean, ShirtFeatures::colourSignature(shirt(blue)));
		check(meanWorst >= thr && meanVsWhite < thr && meanVsBlue < thr,
			L"Colour reference rebuilt from uniform_ref.yml mean colour (no re-save needed)",
			String::Format(L"black worst={0:F2} white={1:F2} blue={2:F2}", meanWorst, meanVsWhite, meanVsBlue));

		// Mask: wall pixels around the shirt are ignored (a raised arm / wide box no longer drags the score down).
		cv::Mat torso(120, 120, CV_8UC3, cv::Scalar(235, 238, 240));      // white wall
		torso(cv::Rect(40, 0, 40, 120)).setTo(black);                    // black shirt: a third of the crop
		cv::Mat mask = cv::Mat::zeros(torso.size(), CV_8U);
		mask(cv::Rect(40, 0, 40, 120)).setTo(255);
		const ShirtFeatures::Colour refBlack = ShirtFeatures::colourSignature(shirt(black));
		const double withWall = ShirtFeatures::colourSimilarity(refBlack, ShirtFeatures::colourSignature(torso));
		const double masked = ShirtFeatures::colourSimilarity(refBlack, ShirtFeatures::colourSignature(torso, mask));
		check(masked >= thr && masked > withWall, L"Shirt colour uses body pixels only (wall in the crop ignored)",
			String::Format(L"with wall={0:F2} body only={1:F2}", withWall, masked));
	}

	// ---- Robustness: what happens on real machines (Thai folders, damaged files, unplugged camera) ----
	{
		String^ tmp = System::IO::Path::Combine(System::IO::Path::GetTempPath(), L"ทดสอบ ระบบ");
		System::IO::Directory::CreateDirectory(tmp);

		// Form 2 saves uniform_ref.yml next to the .exe — must work when that folder has a Thai name.
		String^ refPath = System::IO::Path::Combine(tmp, L"uniform_ref.yml");
		cv::Mat shirt(120, 90, CV_8UC3, cv::Scalar(40, 90, 200));
		const cv::Mat hist = UniformAnalysis::calcHsvHist(shirt);
		cv::Mat loadedHist;
		double loadedThr = 0.0;
		cv::Scalar loadedMean;
		const bool refIo = UniformAnalysis::saveUniformReference(ImageUtils::ManagedToUtf8(refPath), hist, 0.72, cv::Scalar(1, 2, 3)) &&
			UniformAnalysis::loadUniformReference(ImageUtils::ManagedToUtf8(refPath), loadedHist, loadedThr, loadedMean) &&
			cv::norm(loadedHist, hist, cv::NORM_L1) < 1e-4 && std::abs(loadedThr - 0.72) < 1e-9;
		check(refIo, L"uniform_ref.yml save/load in a Thai-named folder", refPath);

		// Damaged / hand-edited files must be rejected, never crash the app or the matcher.
		String^ junkPath = System::IO::Path::Combine(tmp, L"junk.yml");
		System::IO::File::WriteAllText(junkPath, L"%YAML:1.0\nrefHist: [ this is { not valid");
		ShirtFeatures::Reference junkRef;
		ShirtFeatures::Settings junkS;
		const bool junkRejected = !UniformAnalysis::loadUniformReference(ImageUtils::ManagedToUtf8(junkPath), loadedHist, loadedThr, loadedMean) &&
			!ShirtFeatures::load(ImageUtils::ManagedToUtf8(junkPath), junkRef, junkS);
		cv::FileStorage bad(".yml", cv::FileStorage::WRITE | cv::FileStorage::MEMORY);
		std::vector<cv::KeyPoint> twoKps = { cv::KeyPoint(10.0f, 10.0f, 15.0f), cv::KeyPoint(20.0f, 20.0f, 15.0f) };
		cv::write(bad, "keypoints", twoKps);
		bad << "descriptors" << cv::Mat(2, 16, CV_32F, cv::Scalar(1)); // wrong type + width for ORB
		bad << "lbpHist" << cv::Mat(1, 236, CV_32F, cv::Scalar(0.01));
		bad << "normSize" << cv::Size(240, 240);
		String^ badPath = System::IO::Path::Combine(tmp, L"bad_features.yml");
		System::IO::File::WriteAllText(badPath, gcnew String(bad.releaseAndGetString().c_str()));
		const bool badRejected = !ShirtFeatures::load(ImageUtils::ManagedToUtf8(badPath), junkRef, junkS);
		check(junkRejected && badRejected, L"Damaged uniform_ref.yml / uniform_features.yml are rejected safely",
			String::Format(L"garbage rejected={0}, wrong descriptor type rejected={1}", junkRejected, badRejected));

		// Unplugged USB webcam: the pipeline must switch to auto-reconnect instead of stopping for good.
		String^ clipPath = System::IO::Path::Combine(System::IO::Path::GetTempPath(), L"uag_unplug_test.avi");
		{
			cv::VideoWriter w(ImageUtils::ManagedToUtf8(clipPath), cv::VideoWriter::fourcc('M', 'J', 'P', 'G'), 30.0, cv::Size(320, 240));
			for (int i = 0; i < 3; ++i) w.write(cv::Mat(240, 320, CV_8UC3, cv::Scalar(20 * i, 80, 160)));
		}
		cv::VideoCapture clip(ImageUtils::ManagedToUtf8(clipPath)); // ends after 3 frames = "cable pulled"
		CameraManager::CameraConfig usbCfg;
		usbCfg.kind = CameraManager::CameraKind::Usb;
		usbCfg.usbDevicePath = "\\\\?\\usb#vid_0000&pid_0000#uag-selftest#{00000000-0000-0000-0000-000000000000}";
		usbCfg.usbDeviceName = "UAG self-test camera";
		bool sawReconnect = false, sawEnded = false;
		if (clip.isOpened()) {
			MonitorVision::AsyncPipeline pipe;
			pipe.start(&clip, cv::Mat(), false, 30.0, nullptr, 0, &usbCfg);
			for (int i = 0; i < 100 && !sawReconnect && !sawEnded; ++i) {
				System::Threading::Thread::Sleep(30);
				MonitorVision::PipelineFrame snap;
				if (pipe.fetchLatest(snap)) { sawReconnect = snap.reconnecting; sawEnded = snap.captureEnded; }
			}
			pipe.stop();
		}
		clip.release();
		try { System::IO::File::Delete(clipPath); } catch (Exception^) {}
		check(sawReconnect && !sawEnded, L"USB webcam unplugged -> pipeline auto-reconnects (does not just stop)",
			String::Format(L"reconnecting={0} ended={1}", sawReconnect, sawEnded));

		try { System::IO::Directory::Delete(tmp, true); } catch (Exception^) {}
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
	cv::utils::logging::setLogLevel(cv::utils::logging::LOG_LEVEL_WARNING);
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
		if (args[1] == L"--colour-live-check") {
			// Real sensor, changing "light": reference shirt colour at auto exposure, then re-score the same person at
			// darker / brighter manual exposures. Prints the old H-S score and the new Lab score side by side.
			String^ segPath = System::IO::Path::Combine(Application::StartupPath, L"yolov8n-seg.onnx");
			array<Byte>^ bytes = System::IO::File::ReadAllBytes(segPath);
			std::vector<unsigned char> buf(static_cast<size_t>(bytes->Length));
			System::Runtime::InteropServices::Marshal::Copy(bytes, 0, IntPtr(buf.data()), bytes->Length);
			std::string err;
			if (!MonitorVision::loadModel(buf, err)) { Console::WriteLine(L"model load failed"); return 1; }
			cv::VideoCapture cap(0, cv::CAP_DSHOW);
			if (!cap.isOpened()) { Console::WriteLine(L"camera failed"); return 1; }
			cap.set(cv::CAP_PROP_FRAME_WIDTH, 1280);
			cap.set(cv::CAP_PROP_FRAME_HEIGHT, 720);
			auto grab = [&cap](int n) { cv::Mat f; for (int i = 0; i < n; ++i) cap.read(f); return f.clone(); };
			cv::Mat refFrame = grab(30);
			std::vector<MonitorVision::Silhouette> sils;
			std::vector<cv::Rect> boxes = MonitorVision::detectPeopleWithMasks(refFrame, &sils);
			if (boxes.empty()) { Console::WriteLine(L"no person in front of the camera"); return 1; }
			// Reference = torso of the first person, body pixels only (what Form 1 measures).
			ShirtFeatures::shared() = ShirtFeatures::Reference();
			AppState::get().refHist = cv::Mat();
			std::vector<PersonResult> r0 = MonitorVision::evaluatePeople(refFrame, boxes, false, &sils);
			const cv::Rect t = r0[0].torsoRect;
			cv::Mat body = cv::Mat::zeros(refFrame.size(), CV_8U);
			cv::drawContours(body, sils[0], -1, cv::Scalar(255), cv::FILLED);
			AppState::get().refHist = UniformAnalysis::calcHsvHist(refFrame(t));
			ShirtFeatures::Reference ref;
			ref.colour = ShirtFeatures::colourSignature(refFrame(t), body(t));
			Console::WriteLine(L"reference torso {0}x{1} at ({2},{3})  L={4} coloured={5:P0}", t.width, t.height, t.x, t.y,
				ref.colour.medianL, ref.colour.chromaFrac);
			cv::imwrite(ImageUtils::ManagedToUtf8(System::IO::Path::Combine(Application::StartupPath, L"colour_ref.jpg")), refFrame);
			cap.set(cv::CAP_PROP_AUTO_EXPOSURE, 0.25); // manual
			for (int ev = -9; ev <= -3; ++ev) {
				cap.set(cv::CAP_PROP_EXPOSURE, ev);
				cv::Mat f = grab(12);
				std::vector<MonitorVision::Silhouette> s2;
				std::vector<cv::Rect> b2 = MonitorVision::detectPeopleWithMasks(f, &s2);
				if (b2.empty()) { Console::WriteLine(L"exposure {0}: no person", ev); continue; }
				ShirtFeatures::shared() = ShirtFeatures::Reference();
				const double oldScore = MonitorVision::evaluatePeople(f, b2, true, &s2)[0].score;
				ShirtFeatures::shared() = ref;
				const PersonResult nr = MonitorVision::evaluatePeople(f, b2, true, &s2)[0];
				Console::WriteLine(L"exposure {0,3}: frame brightness {1,5:F1}  old H-S score {2:F2}  new score {3:F2}",
					ev, cv::mean(f)[1], oldScore, nr.score);
				if (ev == -9 || ev == -3) {
					cv::imwrite(ImageUtils::ManagedToUtf8(System::IO::Path::Combine(Application::StartupPath,
						String::Format(L"colour_ev{0}.jpg", -ev))), f);
				}
			}
			cap.set(cv::CAP_PROP_AUTO_EXPOSURE, 0.75); // back to automatic
			grab(3);
			ShirtFeatures::shared() = ShirtFeatures::Reference();
			return 0;
		}
		if (args[1] == L"--features-live-check" && args->Length > 2) {
			// Real-camera check of logo/text + pattern matching: reference from frame A, verify on frame B 1.5 s later.
			String^ modelPath = System::IO::Path::Combine(Application::StartupPath, L"yolov8n.onnx");
			array<Byte>^ bytes = System::IO::File::ReadAllBytes(modelPath);
			std::vector<unsigned char> buf(static_cast<size_t>(bytes->Length));
			System::Runtime::InteropServices::Marshal::Copy(bytes, 0, IntPtr(buf.data()), bytes->Length);
			std::string err;
			cv::VideoCapture cap;
			cv::Mat frame;
			std::string backend;
			if (!MonitorVision::loadModel(buf, err) || !MonitorVision::openCameraOptimal(cap, frame, backend)) {
				Console::WriteLine(L"[FAIL] model or camera unavailable");
				return 1;
			}
			auto grabPerson = [&](cv::Mat& out, cv::Rect& person) {
				for (int i = 0; i < 90; ++i) {
					if (!cap.read(out) || out.empty()) continue;
					std::vector<cv::Rect> boxes = detectPeople(out);
					if (boxes.empty()) continue;
					person = *std::max_element(boxes.begin(), boxes.end(), [](const cv::Rect& a, const cv::Rect& b) { return a.area() < b.area(); });
					return true;
				}
				return false;
			};
			for (int i = 0; i < 15; ++i) cap.read(frame); // let auto-exposure settle
			cv::Mat a, b;
			cv::Rect pa, pb;
			if (!grabPerson(a, pa)) {
				Console::WriteLine(L"[SKIP] nobody in front of the camera");
				return 2;
			}
			const cv::Rect probe = MonitorVision::torsoProbeBox(a.size(), pa);
			const cv::Rect chest = UniformAnalysis::computeTorsoRect(a.size(), probe);
			ShirtFeatures::buildReference(a(chest), ShirtFeatures::shared());
			AppState::get().refHist = calcTorsoHist(a, probe);
			System::Threading::Thread::Sleep(1500);
			if (!grabPerson(b, pb)) {
				Console::WriteLine(L"[SKIP] person left before the second frame");
				return 2;
			}
			const std::vector<PersonResult> res = MonitorVision::evaluatePeople(b, { pb }, true);
			cv::Mat canvas = b.clone();
			MonitorVision::OverlayOptions opt;
			opt.hasReference = true;
			MonitorVision::drawOverlay(canvas, res, opt);
			cv::rectangle(a, chest, cv::Scalar(4, 138, 202), 2);
			cv::Mat side;
			cv::resize(a, a, cv::Size(canvas.cols / 2, canvas.rows / 2));
			cv::Mat small;
			cv::resize(canvas, small, a.size());
			cv::hconcat(a, small, side);
			cv::imwrite(ImageUtils::ManagedToUtf8(args[2]), side);
			const PersonResult& r = res.front();
			Console::WriteLine(L"FEATURES_LIVE refKeypoints={0} hasLogo={1} logoChecked={2} logoFound={3} inliers={4} pattern={5:F2} colour={6:F2} uniformOk={7}",
				ShirtFeatures::shared().keypoints.size(), ShirtFeatures::shared().hasLogo(), r.logoChecked, r.logoFound,
				r.logoInliers, r.patternScore, r.score, r.uniformOk);
			return 0;
		}
		if (args[1] == L"--bench-camera") {
			// Real WinForms message-loop benchmark for Form 1 live camera pipeline: --bench-camera [seconds]
			double durationSec = 4.0;
			if (args->Length > 2) {
				double parsed = 0.0;
				if (Double::TryParse(args[2], parsed) && parsed >= 1.0 && parsed <= 600.0) {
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
