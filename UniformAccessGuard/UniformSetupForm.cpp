#include "UniformSetupForm.h"
#include "AlertSystem.h"
#include "AppState.h"
#include "UniformAnalysis.h"
#include "ImageUtils.h"

#pragma managed(push, off)
#include <opencv2/videoio.hpp>
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#pragma managed(pop)

struct UniformSetupNative {
	cv::Mat refImage;
	cv::Mat testImage;
	cv::Mat draftHist;
	cv::Mat testHist;
	cv::Rect refRoi;
	cv::Rect testRoi;
	cv::Scalar meanBgr = cv::Scalar(210, 214, 220);
	cv::Scalar meanHsv = cv::Scalar(0, 0, 0);
	bool hasMeanColor = false;
	bool isTestMode = false;
	cv::VideoCapture cap;

	const cv::Mat& activeImage() const {
		return isTestMode ? testImage : refImage;
	}

	const cv::Rect& activeRoi() const {
		return isTestMode ? testRoi : refRoi;
	}
};

namespace UniformAccessGuard {

	static void ReplacePictureBoxImage(System::Windows::Forms::PictureBox^ pb, System::Drawing::Bitmap^ newBmp) {
		System::Drawing::Image^ oldImg = pb->Image;
		pb->Image = newBmp;
		if (oldImg != nullptr) {
			delete oldImg;
		}
	}

	System::String^ UniformSetupForm::GetReferenceFilePath() {
		return System::IO::Path::Combine(System::Windows::Forms::Application::StartupPath, L"uniform_ref.yml");
	}

	double UniformSetupForm::CurrentThreshold() {
		return static_cast<double>(this->trkThreshold->Value) / 100.0;
	}

	void UniformSetupForm::ReleaseNativeState() {
		if (this->tmrCamera != nullptr && this->tmrCamera->Enabled) {
			this->tmrCamera->Stop();
		}
		if (m_native != nullptr) {
			if (m_native->cap.isOpened()) {
				m_native->cap.release();
			}
			delete m_native;
			m_native = nullptr;
		}
		m_cameraActive = false;
	}

	void UniformSetupForm::StopCamera(bool keepLastFrame) {
		if (this->tmrCamera->Enabled) {
			this->tmrCamera->Stop();
		}
		if (m_native != nullptr && m_native->cap.isOpened()) {
			m_native->cap.release();
		}
		m_cameraActive = false;
		this->btnCamera->Text = L"Capture Camera";

		if (keepLastFrame && m_native != nullptr && !m_native->refImage.empty()) {
			this->lblRoiStatus->Text = System::String::Format(
				L"Captured frame ({0}x{1}). Drag ROI on the shirt (minimum {2}x{2} px).",
				m_native->refImage.cols, m_native->refImage.rows, UniformAnalysis::kMinRoiSize);
		}
		UpdateModeBanner();
	}

	void UniformSetupForm::UpdateSamplePicture() {
		if (m_native == nullptr) {
			return;
		}
		const cv::Mat& img = m_native->activeImage();
		if (img.empty()) {
			ReplacePictureBoxImage(this->picSample, nullptr);
		}
		else {
			ReplacePictureBoxImage(this->picSample, MatToBitmap(img));
		}
		this->picSample->Invalidate();
	}

	void UniformSetupForm::UpdateHistogramPreview() {
		if (m_native == nullptr) {
			return;
		}
		const int w = std::max(280, this->picHistogram->ClientSize.Width);
		const int h = std::max(180, this->picHistogram->ClientSize.Height);
		cv::Mat preview = UniformAnalysis::renderCompositeHistPreview(m_native->draftHist, w, h);
		ReplacePictureBoxImage(this->picHistogram, MatToBitmap(preview));
	}

	void UniformSetupForm::UpdateMeanColorDisplay() {
		if (m_native == nullptr || !m_native->hasMeanColor) {
			this->pnlMeanColor->BackColor = System::Drawing::Color::FromArgb(210, 214, 220);
			this->lblMeanColorInfo->Text = L"RGB: --, --, --  |  HSV: --, --, --";
			return;
		}

		const int b = std::clamp(static_cast<int>(std::lround(m_native->meanBgr[0])), 0, 255);
		const int g = std::clamp(static_cast<int>(std::lround(m_native->meanBgr[1])), 0, 255);
		const int r = std::clamp(static_cast<int>(std::lround(m_native->meanBgr[2])), 0, 255);
		this->pnlMeanColor->BackColor = System::Drawing::Color::FromArgb(r, g, b);

		const int hDeg = std::clamp(static_cast<int>(std::lround(m_native->meanHsv[0] * 2.0)), 0, 360);
		const int sVal = std::clamp(static_cast<int>(std::lround(m_native->meanHsv[1])), 0, 255);
		const int vVal = std::clamp(static_cast<int>(std::lround(m_native->meanHsv[2])), 0, 255);

		this->lblMeanColorInfo->Text = System::String::Format(
			L"RGB: {0}, {1}, {2}  |  HSV: {3} deg, {4}, {5}",
			r, g, b, hDeg, sVal, vVal);
	}

	void UniformSetupForm::UpdateThresholdDisplay() {
		this->lblThreshold->Text = System::String::Format(L"Threshold: {0:F2}", CurrentThreshold());
	}

	void UniformSetupForm::UpdateTestResultBadge() {
		if (!m_hasTestScore) {
			this->lblTestResult->BackColor = System::Drawing::Color::FromArgb(243, 244, 246);
			this->lblTestResult->ForeColor = System::Drawing::Color::FromArgb(75, 85, 99);
			this->lblTestResult->Text = (m_native != nullptr && !m_native->draftHist.empty())
				? L"Score: --  (Click 'Test Image...' to verify)"
				: L"Score: --  (Select ROI first, then click Test Image)";
			return;
		}

		const bool passed = (m_lastTestScore >= CurrentThreshold());
		if (passed) {
			this->lblTestResult->BackColor = System::Drawing::Color::FromArgb(220, 252, 231);
			this->lblTestResult->ForeColor = System::Drawing::Color::FromArgb(21, 128, 61);
			this->lblTestResult->Text = System::String::Format(L"Score: {0:F2}  |  PASS (Authorized)", m_lastTestScore);
		}
		else {
			this->lblTestResult->BackColor = System::Drawing::Color::FromArgb(254, 226, 226);
			this->lblTestResult->ForeColor = System::Drawing::Color::FromArgb(185, 28, 28);
			this->lblTestResult->Text = System::String::Format(L"Score: {0:F2}  |  FAIL (Mismatch)", m_lastTestScore);
		}
	}

	void UniformSetupForm::UpdateModeBanner() {
		if (m_cameraActive) {
			this->lblModeBanner->BackColor = System::Drawing::Color::FromArgb(254, 243, 199);
			this->lblModeBanner->ForeColor = System::Drawing::Color::FromArgb(146, 64, 14);
			this->lblModeBanner->Text = L"Mode: Live Camera Preview - Click 'Freeze Frame' to capture a still photo for ROI selection";
		}
		else if (m_native != nullptr && m_native->isTestMode) {
			this->lblModeBanner->BackColor = System::Drawing::Color::FromArgb(238, 242, 255);
			this->lblModeBanner->ForeColor = System::Drawing::Color::FromArgb(55, 48, 163);
			this->lblModeBanner->Text = L"Mode: Testing Image - Drag ROI on the test shirt to re-score (Reference histogram is preserved)";
		}
		else {
			this->lblModeBanner->BackColor = System::Drawing::Color::FromArgb(235, 242, 252);
			this->lblModeBanner->ForeColor = System::Drawing::Color::FromArgb(30, 64, 120);
			this->lblModeBanner->Text = L"Mode: Reference Uniform - Load an image or capture camera, then drag ROI on the shirt";
		}
		this->btnBackToRef->Enabled = (m_native != nullptr && m_native->isTestMode);
	}

	void UniformSetupForm::ReportTestResultToAlertSystem() {
		if (m_native == nullptr || !m_native->isTestMode || m_native->testImage.empty() || !m_hasTestScore) {
			return;
		}

		const double threshold = CurrentThreshold();
		const bool passed = (m_lastTestScore >= threshold);
		const cv::Rect roi = (m_native->testRoi.width > 0 && m_native->testRoi.height > 0)
			? m_native->testRoi
			: cv::Rect(0, 0, m_native->testImage.cols, m_native->testImage.rows);

		PersonResult pr;
		pr.box = roi;
		pr.foot = cv::Point(roi.x + roi.width / 2, roi.y + roi.height);
		pr.inZone = true;
		pr.uniformOk = passed;
		pr.score = m_lastTestScore;
		std::vector<PersonResult> results = { pr };

		const double prevCooldown = AlertSystem::getCooldownSeconds();
		AlertSystem::setCooldownSeconds(0.0);

		if (passed) {
			// Authorized shirt: reset consecutive bad counter, record sample, do NOT trigger alert
			raiseAlert(m_native->testImage, results);
		}
		else {
			// Mismatch detected in Form 2: annotate Test ROI and feed 5 consecutive frames to Form 3's raiseAlert()
			cv::Mat annotated = m_native->testImage.clone();
			cv::rectangle(annotated, roi, cv::Scalar(40, 40, 225), 3);

			char tagBuf[64];
			std::snprintf(tagBuf, sizeof(tagBuf), "FAIL %.2f (th %.2f)", m_lastTestScore, threshold);
			const int tagY = std::max(24, roi.y - 8);
			cv::putText(annotated, tagBuf, cv::Point(std::max(8, roi.x), tagY),
				cv::FONT_HERSHEY_SIMPLEX, 0.65, cv::Scalar(35, 35, 225), 2, cv::LINE_AA);

			const int requiredFrames = std::max(1, AppState::get().alertFrames);
			for (int f = 0; f < requiredFrames; ++f) {
				raiseAlert(annotated, results);
			}
		}

		AlertSystem::setCooldownSeconds(prevCooldown);
	}

	System::Void UniformSetupForm::UniformSetupForm_Load(System::Object^ sender, System::EventArgs^ e) {
		if (m_native == nullptr) {
			m_native = new UniformSetupNative();
		}

		AppState& state = AppState::get();
		bool loadedFromDisk = false;

		// Load persisted uniform_ref.yml automatically if AppState has not been populated yet
		if (state.refHist.empty()) {
			cv::Mat loadedHist;
			double loadedThreshold = state.threshold;
			cv::Scalar loadedMean;
			const std::string ymlPath = ImageUtils::ManagedToUtf8(GetReferenceFilePath());
			if (UniformAnalysis::loadUniformReference(ymlPath, loadedHist, loadedThreshold, loadedMean)) {
				state.refHist = loadedHist.clone();
				state.threshold = loadedThreshold;
				m_native->meanBgr = loadedMean;
				m_native->hasMeanColor = true;

				cv::Mat bgrPx(1, 1, CV_8UC3, loadedMean);
				cv::Mat hsvPx;
				cv::cvtColor(bgrPx, hsvPx, cv::COLOR_BGR2HSV);
				const cv::Vec3b hsv = hsvPx.at<cv::Vec3b>(0, 0);
				m_native->meanHsv = cv::Scalar(hsv[0], hsv[1], hsv[2]);
				loadedFromDisk = true;
			}
		}

		if (!state.refHist.empty()) {
			m_native->draftHist = state.refHist.clone();
			if (!m_native->hasMeanColor) {
				m_native->meanBgr = UniformAnalysis::estimateMeanBgrFromHist(m_native->draftHist);
				cv::Mat bgrPx(1, 1, CV_8UC3, m_native->meanBgr);
				cv::Mat hsvPx;
				cv::cvtColor(bgrPx, hsvPx, cv::COLOR_BGR2HSV);
				const cv::Vec3b hsv = hsvPx.at<cv::Vec3b>(0, 0);
				m_native->meanHsv = cv::Scalar(hsv[0], hsv[1], hsv[2]);
				m_native->hasMeanColor = true;
			}
		}

		const int sliderVal = std::clamp(static_cast<int>(std::lround(state.threshold * 100.0)), 0, 100);
		this->trkThreshold->Value = sliderVal;

		UpdateThresholdDisplay();
		UpdateHistogramPreview();
		UpdateMeanColorDisplay();
		UpdateTestResultBadge();
		UpdateModeBanner();

		if (loadedFromDisk) {
			this->lblRoiStatus->Text = L"Loaded saved reference from uniform_ref.yml. You can test images directly or load a new reference.";
		}
		else if (!m_native->draftHist.empty()) {
			this->lblRoiStatus->Text = L"Loaded active reference from AppState. Drag a new ROI to update or test another image.";
		}
	}

	System::Void UniformSetupForm::UniformSetupForm_FormClosing(System::Object^ sender, System::Windows::Forms::FormClosingEventArgs^ e) {
		StopCamera(false);
	}

	System::Void UniformSetupForm::btnLoadImage_Click(System::Object^ sender, System::EventArgs^ e) {
		if (m_native == nullptr) {
			return;
		}
		StopCamera(false);

		this->openImageDialog->Title = L"Select Reference Uniform Image";
		if (this->openImageDialog->ShowDialog(this) != System::Windows::Forms::DialogResult::OK) {
			return;
		}

		cv::Mat img = ImageUtils::LoadImageUnicode(this->openImageDialog->FileName);
		if (img.empty()) {
			MessageBox::Show(this,
				L"Failed to load the selected image file. Please choose a valid JPG, PNG, or BMP image.",
				L"Load Image Error", MessageBoxButtons::OK, MessageBoxIcon::Error);
			return;
		}

		m_native->refImage = img;
		m_native->refRoi = cv::Rect();
		m_native->isTestMode = false;
		m_isDragging = false;

		UpdateModeBanner();
		UpdateSamplePicture();
		this->lblRoiStatus->Text = System::String::Format(
			L"Loaded reference image ({0}x{1}). Drag ROI on the shirt (minimum {2}x{2} px).",
			img.cols, img.rows, UniformAnalysis::kMinRoiSize);
	}

	System::Void UniformSetupForm::btnCamera_Click(System::Object^ sender, System::EventArgs^ e) {
		if (m_native == nullptr) {
			return;
		}

		if (m_cameraActive) {
			// Freeze current webcam frame for ROI selection
			StopCamera(true);
			return;
		}

		// Switch back to Reference mode when starting webcam
		m_native->isTestMode = false;
		m_native->refRoi = cv::Rect();
		m_isDragging = false;

		bool opened = m_native->cap.open(0, cv::CAP_DSHOW);
		if (!opened) {
			opened = m_native->cap.open(0);
		}
		if (!opened) {
			MessageBox::Show(this,
				L"Unable to open webcam (camera index 0). Please check camera connection and permissions.",
				L"Webcam Error", MessageBoxButtons::OK, MessageBoxIcon::Warning);
			return;
		}

		m_cameraActive = true;
		this->btnCamera->Text = L"Freeze Frame";
		UpdateModeBanner();
		this->lblRoiStatus->Text = L"Webcam active. Position uniform in view, then click 'Freeze Frame'.";
		this->tmrCamera->Start();
	}

	System::Void UniformSetupForm::tmrCamera_Tick(System::Object^ sender, System::EventArgs^ e) {
		if (m_native == nullptr || !m_cameraActive || !m_native->cap.isOpened()) {
			return;
		}

		cv::Mat frame;
		if (m_native->cap.read(frame) && !frame.empty()) {
			m_native->refImage = frame;
			UpdateSamplePicture();
		}
	}

	System::Void UniformSetupForm::picSample_MouseDown(System::Object^ sender, System::Windows::Forms::MouseEventArgs^ e) {
		if (m_native == nullptr || e->Button != System::Windows::Forms::MouseButtons::Left) {
			return;
		}
		if (m_cameraActive) {
			this->lblRoiStatus->Text = L"Click 'Freeze Frame' first before dragging an ROI.";
			return;
		}
		if (m_native->activeImage().empty()) {
			return;
		}

		m_isDragging = true;
		m_dragStartClient = e->Location;
		m_dragCurrentClient = e->Location;
		this->picSample->Invalidate();
	}

	System::Void UniformSetupForm::picSample_MouseMove(System::Object^ sender, System::Windows::Forms::MouseEventArgs^ e) {
		if (!m_isDragging || m_native == nullptr || m_native->activeImage().empty()) {
			return;
		}
		m_dragCurrentClient = e->Location;
		this->picSample->Invalidate();
	}

	System::Void UniformSetupForm::picSample_MouseUp(System::Object^ sender, System::Windows::Forms::MouseEventArgs^ e) {
		if (!m_isDragging || e->Button != System::Windows::Forms::MouseButtons::Left || m_native == nullptr) {
			return;
		}
		m_isDragging = false;
		m_dragCurrentClient = e->Location;

		const cv::Mat& activeImg = m_native->activeImage();
		if (activeImg.empty()) {
			this->picSample->Invalidate();
			return;
		}

		const cv::Point p1 = ImageUtils::toImagePoint(m_dragStartClient, this->picSample->ClientSize, activeImg.size());
		const cv::Point p2 = ImageUtils::toImagePoint(m_dragCurrentClient, this->picSample->ClientSize, activeImg.size());

		const int x = std::min(p1.x, p2.x);
		const int y = std::min(p1.y, p2.y);
		const int w = std::abs(p2.x - p1.x);
		const int h = std::abs(p2.y - p1.y);
		const cv::Rect rawRect(x, y, w, h);
		const cv::Rect clampedRect = rawRect & cv::Rect(0, 0, activeImg.cols, activeImg.rows);

		// Per Flowchart 4.3: reject ROI smaller than 20x20 px
		if (clampedRect.width < UniformAnalysis::kMinRoiSize || clampedRect.height < UniformAnalysis::kMinRoiSize) {
			this->lblRoiStatus->Text = System::String::Format(
				L"ROI too small ({0}x{1} px). Please drag at least {2}x{2} px on the shirt.",
				clampedRect.width, clampedRect.height, UniformAnalysis::kMinRoiSize);
			this->picSample->Invalidate();
			return;
		}

		const cv::Mat roiPatch = activeImg(clampedRect);

		if (m_native->isTestMode) {
			// Evaluate dragged ROI on test image without modifying draft reference histogram
			m_native->testRoi = clampedRect;
			m_native->testHist = UniformAnalysis::calcHsvHist(roiPatch);
			m_lastTestScore = UniformAnalysis::compareUniformHist(m_native->draftHist, m_native->testHist);
			m_hasTestScore = true;

			UpdateTestResultBadge();
			ReportTestResultToAlertSystem();
			this->lblRoiStatus->Text = System::String::Format(
				L"Test ROI: ({0}, {1}) {2}x{3} px  |  Similarity Score: {4:F3}",
				clampedRect.x, clampedRect.y, clampedRect.width, clampedRect.height, m_lastTestScore);
		}
		else {
			// Compute candidate reference H-S histogram & mean color
			m_native->refRoi = clampedRect;
			m_native->draftHist = UniformAnalysis::calcHsvHist(roiPatch);
			m_native->meanBgr = UniformAnalysis::calcMeanBgr(roiPatch);
			m_native->meanHsv = UniformAnalysis::calcMeanHsv(roiPatch);
			m_native->hasMeanColor = true;

			// If a test histogram already exists, refresh its score against the new reference
			if (!m_native->testHist.empty()) {
				m_lastTestScore = UniformAnalysis::compareUniformHist(m_native->draftHist, m_native->testHist);
				m_hasTestScore = true;
			}

			UpdateHistogramPreview();
			UpdateMeanColorDisplay();
			UpdateTestResultBadge();
			this->lblRoiStatus->Text = System::String::Format(
				L"Reference ROI: ({0}, {1}) {2}x{3} px  |  H-S Histogram ready. Click 'Save Reference' when satisfied.",
				clampedRect.x, clampedRect.y, clampedRect.width, clampedRect.height);
		}

		this->picSample->Invalidate();
	}

	System::Void UniformSetupForm::picSample_Paint(System::Object^ sender, System::Windows::Forms::PaintEventArgs^ e) {
		if (m_native == nullptr || m_native->activeImage().empty() || m_cameraActive) {
			return;
		}

		const cv::Mat& activeImg = m_native->activeImage();
		System::Drawing::Rectangle drawRect;
		bool hasRect = false;

		if (m_isDragging) {
			const cv::Point p1 = ImageUtils::toImagePoint(m_dragStartClient, this->picSample->ClientSize, activeImg.size());
			const cv::Point p2 = ImageUtils::toImagePoint(m_dragCurrentClient, this->picSample->ClientSize, activeImg.size());
			const cv::Rect dragImgRect(
				std::min(p1.x, p2.x),
				std::min(p1.y, p2.y),
				std::abs(p2.x - p1.x),
				std::abs(p2.y - p1.y));
			drawRect = ImageUtils::toControlRect(dragImgRect, this->picSample->ClientSize, activeImg.size());
			hasRect = (drawRect.Width > 1 && drawRect.Height > 1);
		}
		else {
			const cv::Rect& savedRect = m_native->activeRoi();
			if (savedRect.width > 0 && savedRect.height > 0) {
				drawRect = ImageUtils::toControlRect(savedRect, this->picSample->ClientSize, activeImg.size());
				hasRect = (drawRect.Width > 1 && drawRect.Height > 1);
			}
		}

		if (!hasRect) {
			return;
		}

		System::Drawing::Color borderColor;
		System::String^ tagText;

		if (m_native->isTestMode) {
			if (m_isDragging) {
				borderColor = System::Drawing::Color::FromArgb(59, 130, 246);
				tagText = L"Test ROI";
			}
			else if (m_hasTestScore && m_lastTestScore >= CurrentThreshold()) {
				borderColor = System::Drawing::Color::FromArgb(22, 163, 74);
				tagText = System::String::Format(L"Test ROI: {0:F2} PASS", m_lastTestScore);
			}
			else {
				borderColor = System::Drawing::Color::FromArgb(220, 38, 38);
				tagText = System::String::Format(L"Test ROI: {0:F2} FAIL", m_lastTestScore);
			}
		}
		else {
			borderColor = System::Drawing::Color::FromArgb(245, 130, 32);
			tagText = L"Ref ROI";
		}

		System::Drawing::SolidBrush^ fillBrush = gcnew System::Drawing::SolidBrush(
			System::Drawing::Color::FromArgb(35, borderColor));
		System::Drawing::Pen^ dashPen = gcnew System::Drawing::Pen(borderColor, 2.5F);
		dashPen->DashStyle = System::Drawing::Drawing2D::DashStyle::Dash;

		try {
			e->Graphics->FillRectangle(fillBrush, drawRect);
			e->Graphics->DrawRectangle(dashPen, drawRect);

			System::Drawing::Font^ tagFont = gcnew System::Drawing::Font(L"Segoe UI", 8.5F, System::Drawing::FontStyle::Bold);
			System::Drawing::SolidBrush^ tagBg = gcnew System::Drawing::SolidBrush(borderColor);
			System::Drawing::SolidBrush^ tagFg = gcnew System::Drawing::SolidBrush(System::Drawing::Color::White);
			try {
				System::Drawing::SizeF textSz = e->Graphics->MeasureString(tagText, tagFont);
				int tagY = (drawRect.Y >= static_cast<int>(textSz.Height) + 4)
					? (drawRect.Y - static_cast<int>(textSz.Height) - 4)
					: (drawRect.Y + 2);
				System::Drawing::RectangleF tagRect(
					static_cast<float>(drawRect.X),
					static_cast<float>(tagY),
					textSz.Width + 8.0F,
					textSz.Height + 2.0F);
				e->Graphics->FillRectangle(tagBg, tagRect);
				e->Graphics->DrawString(tagText, tagFont, tagFg, tagRect.X + 4.0F, tagRect.Y + 1.0F);
			}
			finally {
				delete tagFont;
				delete tagBg;
				delete tagFg;
			}
		}
		finally {
			delete fillBrush;
			delete dashPen;
		}
	}

	System::Void UniformSetupForm::picSample_Resize(System::Object^ sender, System::EventArgs^ e) {
		this->picSample->Invalidate();
	}

	System::Void UniformSetupForm::trkThreshold_Scroll(System::Object^ sender, System::EventArgs^ e) {
		UpdateThresholdDisplay();
		UpdateTestResultBadge();
		if (m_native != nullptr && m_native->isTestMode) {
			this->picSample->Invalidate();
		}
	}

	System::Void UniformSetupForm::btnTestImage_Click(System::Object^ sender, System::EventArgs^ e) {
		if (m_native == nullptr) {
			return;
		}
		if (m_native->draftHist.empty()) {
			MessageBox::Show(this,
				L"Please select an ROI on a reference uniform image first before testing another image.",
				L"Reference Required", MessageBoxButtons::OK, MessageBoxIcon::Information);
			return;
		}

		StopCamera(false);

		this->openImageDialog->Title = L"Select Test Uniform Image";
		if (this->openImageDialog->ShowDialog(this) != System::Windows::Forms::DialogResult::OK) {
			return;
		}

		cv::Mat testImg = ImageUtils::LoadImageUnicode(this->openImageDialog->FileName);
		if (testImg.empty()) {
			MessageBox::Show(this,
				L"Failed to load the test image file. Please choose a valid JPG, PNG, or BMP image.",
				L"Load Test Image Error", MessageBoxButtons::OK, MessageBoxIcon::Error);
			return;
		}

		m_native->testImage = testImg;
		m_native->isTestMode = true;
		m_isDragging = false;

		// Immediately evaluate default center ROI so user gets instant feedback,
		// while allowing them to drag a custom ROI on the test shirt for exact measurement.
		m_native->testRoi = UniformAnalysis::computeDefaultTestRect(testImg.size());
		if (m_native->testRoi.width >= UniformAnalysis::kMinRoiSize &&
			m_native->testRoi.height >= UniformAnalysis::kMinRoiSize) {
			m_native->testHist = UniformAnalysis::calcHsvHist(testImg(m_native->testRoi));
			m_lastTestScore = UniformAnalysis::compareUniformHist(m_native->draftHist, m_native->testHist);
			m_hasTestScore = true;
		}
		else {
			m_native->testHist = UniformAnalysis::calcHsvHist(testImg);
			m_lastTestScore = UniformAnalysis::compareUniformHist(m_native->draftHist, m_native->testHist);
			m_hasTestScore = true;
		}

		UpdateModeBanner();
		UpdateTestResultBadge();
		UpdateSamplePicture();
		ReportTestResultToAlertSystem();
		this->lblRoiStatus->Text = System::String::Format(
			L"Test image loaded ({0}x{1}). Auto-evaluated center ROI (Score: {2:F3}). Drag on the shirt to re-test a specific area.",
			testImg.cols, testImg.rows, m_lastTestScore);
	}

	System::Void UniformSetupForm::btnBackToRef_Click(System::Object^ sender, System::EventArgs^ e) {
		if (m_native == nullptr) {
			return;
		}
		m_native->isTestMode = false;
		m_isDragging = false;
		UpdateModeBanner();
		UpdateSamplePicture();
		if (!m_native->refImage.empty()) {
			this->lblRoiStatus->Text = System::String::Format(
				L"Returned to reference image ({0}x{1}).",
				m_native->refImage.cols, m_native->refImage.rows);
		}
		else {
			this->lblRoiStatus->Text = L"Returned to reference mode. Load an image or capture camera to update ROI.";
		}
	}

	System::Void UniformSetupForm::btnSaveRef_Click(System::Object^ sender, System::EventArgs^ e) {
		if (m_native == nullptr || m_native->draftHist.empty()) {
			MessageBox::Show(this,
				L"No reference histogram available yet. Load an image (or capture camera) and drag an ROI on the shirt first.",
				L"Cannot Save Reference", MessageBoxButtons::OK, MessageBoxIcon::Warning);
			return;
		}

		const double threshold = CurrentThreshold();
		AppState& state = AppState::get();
		state.refHist = m_native->draftHist.clone();
		state.threshold = threshold;

		const std::string ymlPath = ImageUtils::ManagedToUtf8(GetReferenceFilePath());
		const bool savedToDisk = UniformAnalysis::saveUniformReference(
			ymlPath, state.refHist, state.threshold, m_native->meanBgr);

		if (savedToDisk) {
			this->lblRoiStatus->Text = System::String::Format(
				L"Reference saved to AppState and uniform_ref.yml (Threshold = {0:F2}).", threshold);
			MessageBox::Show(this,
				System::String::Format(
					L"Reference uniform saved successfully!\n\nThreshold: {0:F2}\nSaved to: AppState & uniform_ref.yml",
					threshold),
				L"Reference Saved", MessageBoxButtons::OK, MessageBoxIcon::Information);
		}
		else {
			this->lblRoiStatus->Text = System::String::Format(
				L"Reference saved to AppState (Threshold = {0:F2}), but could not write uniform_ref.yml.", threshold);
			MessageBox::Show(this,
				System::String::Format(
					L"Reference saved to AppState (Threshold: {0:F2}),\nbut writing uniform_ref.yml failed.",
					threshold),
				L"Partial Save", MessageBoxButtons::OK, MessageBoxIcon::Warning);
		}
	}

} // namespace UniformAccessGuard
