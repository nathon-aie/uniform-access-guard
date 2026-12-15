#include "UniformSetupForm.h"
#include "AlertLogForm.h"
#include "AlertSystem.h"
#include "AppState.h"
#include "UniformAnalysis.h"
#include "ImageUtils.h"

#pragma managed(push, off)
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <cmath>
#pragma managed(pop)

using namespace System;
using namespace System::Windows::Forms;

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
		AppState::get().events.clear();
		AlertSystem::resetState();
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
		const bool f2ToF3Ok = (!f2Result.uniformOk && AppState::get().events.size() == 1 &&
			std::abs(AppState::get().events[0].score - f2Score) < 1e-6);
		check(f2ToF3Ok,
			L"End-to-end Form 2 (uniformScore) -> Form 3 (raiseAlert) pipeline",
			String::Format(L"score={0:F4}, loggedEvents={1}", f2Score, AppState::get().events.size()));

		// Clean up temporary self-test artifacts
		AppState::get().events.clear();
		AlertSystem::resetState();
		AlertSystem::setSoundEnabled(true);
		AlertSystem::setCooldownSeconds(2.0);
		if (System::IO::Directory::Exists(testAlertDirManaged)) {
			System::IO::Directory::Delete(testAlertDirManaged, true);
		}
	}

	Console::WriteLine(L"Self-test complete: {0} failed.", failed);
	return (failed == 0) ? 0 : 1;
}

int __stdcall WinMain(struct HINSTANCE__*, struct HINSTANCE__*, char*, int) {
	array<String^>^ args = Environment::GetCommandLineArgs();
	if (args != nullptr && args->Length > 1 && args[1] == L"--self-test") {
		return RunSelfTests();
	}

	Application::EnableVisualStyles();
	Application::SetCompatibleTextRenderingDefault(false);
	UniformAccessGuard::AlertLogForm::EnsureAudioBridgeRegistered();

	if (args != nullptr && args->Length > 1 && args[1] == L"--uniform-setup") {
		UniformAccessGuard::UniformSetupForm setupForm;
		Application::Run(%setupForm);
		return 0;
	}

	UniformAccessGuard::AlertLogForm alertForm;
	Application::Run(%alertForm);
	return 0;
}
