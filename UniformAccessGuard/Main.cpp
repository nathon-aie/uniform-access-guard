#include "UniformSetupForm.h"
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
	UniformAccessGuard::UniformSetupForm form;
	Application::Run(%form);
	return 0;
}
