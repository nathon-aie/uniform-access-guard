#include "UniformSetupForm.h"
#include "CameraSelectForm.h"
#include "AppState.h"
#include "UniformAnalysis.h"
#include "ShirtFeatures.h"
#include "MonitorVision.h"
#include "CameraManager.h"
#include "ImageUtils.h"

#pragma managed(push, off)
#include <opencv2/videoio.hpp>
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <cmath>
#pragma managed(pop)

struct UniformSetupNative {
	cv::Mat refImage;
	cv::Mat testImage;
	cv::Mat draftHist;
	cv::Mat testHist;
	cv::Rect refRoi;
	cv::Rect testRoi;
	ShirtFeatures::Reference draftFeatures;          // logo / text keypoints + fabric pattern of the reference ROI
	std::vector<cv::Point2f> refKeypointsPreview;    // keypoints in image coords, drawn as gold dots
	ShirtFeatures::Match testMatch;                  // features of the current test ROI vs the reference
	bool hasTestMatch = false;
	cv::Scalar meanBgr = cv::Scalar(210, 214, 220);
	cv::Scalar meanHsv = cv::Scalar(0, 0, 0);
	bool hasMeanColor = false;
	bool isTestMode = false;
	cv::VideoCapture cap;
	CameraManager::LiveFrameGrabber grabber;
	CameraManager::CameraConfig activeCamera;
	unsigned long long lastGrabSeq = 0;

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

	System::String^ UniformSetupForm::GetFeaturesFilePath() {
		return System::IO::Path::Combine(System::Windows::Forms::Application::StartupPath, L"uniform_features.yml");
	}

	// Colour score AND the enabled feature rules (logo only when it could be checked).
	bool UniformSetupForm::TestPasses() {
		if (!m_hasTestScore || m_lastTestScore < CurrentThreshold()) return false;
		if (m_native == nullptr || !m_native->hasTestMatch) return true;
		const ShirtFeatures::Settings& fs = ShirtFeatures::settings();
		if (fs.requireLogo && m_native->testMatch.logoChecked && !m_native->testMatch.logoFound) return false;
		if (fs.requirePattern && m_native->testMatch.patternScore < fs.patternThreshold) return false;
		return true;
	}

	void UniformSetupForm::EvaluateTestFeatures() {
		m_native->hasTestMatch = false;
		const cv::Mat& img = m_native->testImage;
		const cv::Rect roi = m_native->testRoi & cv::Rect(0, 0, img.cols, img.rows);
		if (!m_native->draftFeatures.valid() || roi.area() <= 0) return;
		m_native->testMatch = ShirtFeatures::compare(m_native->draftFeatures, img(roi));
		if (m_native->testMatch.colourScore >= 0.0) {
			m_lastTestScore = m_native->testMatch.colourScore; // same lighting-tolerant score as Form 1 uses
			m_hasTestScore = true;
		}
		for (cv::Point& q : m_native->testMatch.logoQuad) q += roi.tl(); // crop -> image coordinates
		m_native->hasTestMatch = true;
	}

	void UniformSetupForm::UpdateFeaturesCard() {
		const ShirtFeatures::Reference& ref = m_native != nullptr ? m_native->draftFeatures : ShirtFeatures::shared();
		System::String^ text;
		if (!ref.valid()) {
			text = L"ลาก ROI บนเสื้อเพื่อจับจุดเด่น (ครอบตรา/ข้อความด้วยจะดีที่สุด)";
		}
		else if (ref.hasLogo()) {
			text = System::String::Format(L"พบจุดเด่น {0} จุด (ตรา/ข้อความ/ลาย) — ใช้ยืนยันว่าเป็นเสื้อตัวเดียวกัน", ref.keypoints.size());
		}
		else {
			text = L"ไม่พบตรา/ข้อความ (เสื้อเรียบ) — ตรวจด้วยสีและลวดลายผ้า";
		}
		if (m_native != nullptr && m_native->isTestMode && m_native->hasTestMatch) {
			const ShirtFeatures::Match& m = m_native->testMatch;
			System::String^ logo = !m.logoChecked ? L"ตรา: ไม่ได้ตรวจ"
				: (m.logoFound ? System::String::Format(L"ตรา: ตรงกัน {0} จุด", m.inliers) : System::String::Format(L"ตรา: ไม่พบ ({0} จุด)", m.inliers));
			text = System::String::Format(L"{0}   ·   ลวดลาย: {1:F2}", logo, m.patternScore);
		}
		this->lblFeatSummary->Text = text;
	}

	System::Void UniformSetupForm::chkRequireLogo_CheckedChanged(System::Object^, System::EventArgs^) {
		ShirtFeatures::settings().requireLogo = this->chkRequireLogo->Checked;
		UpdateTestResultBadge();
		this->picSample->Invalidate();
	}

	System::Void UniformSetupForm::chkRequirePattern_CheckedChanged(System::Object^, System::EventArgs^) {
		ShirtFeatures::settings().requirePattern = this->chkRequirePattern->Checked;
		UpdateTestResultBadge();
		this->picSample->Invalidate();
	}

	double UniformSetupForm::CurrentThreshold() {
		return static_cast<double>(this->trkThreshold->Value) / 100.0;
	}

	void UniformSetupForm::ReleaseNativeState() {
		if (this->tmrCamera != nullptr && this->tmrCamera->Enabled) {
			this->tmrCamera->Stop();
		}
		if (m_native != nullptr) {
			m_native->grabber.stop();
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
		if (m_native != nullptr) {
			m_native->grabber.stop();
			if (m_native->cap.isOpened()) {
				m_native->cap.release();
			}
		}
		m_cameraActive = false;
		this->btnCamera->Text = L"เปิดกล้อง";

		if (keepLastFrame && m_native != nullptr && !m_native->refImage.empty()) {
			this->lblRoiStatus->Text = System::String::Format(
				L"ถ่ายภาพแล้ว ({0}×{1}) — ลาก ROI บนเสื้อ (อย่างน้อย {2}×{2} px)",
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
			this->lblMeanColorInfo->Text = L"RGB: --, --, --   ·   HSV: --, --, --";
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
			L"RGB: {0}, {1}, {2}   ·   HSV: {3}°, {4}, {5}",
			r, g, b, hDeg, sVal, vVal);
	}

	void UniformSetupForm::UpdateThresholdDisplay() {
		this->lblThreshold->Text = System::String::Format(L"Threshold: {0:F2}   (คะแนน ≥ ค่านี้ = ใส่ถูก)", CurrentThreshold());
	}

	void UniformSetupForm::UpdateTestResultBadge() {
		if (!m_hasTestScore) {
			this->lblTestResult->BackColor = System::Drawing::Color::FromArgb(245, 245, 244);
			this->lblTestResult->ForeColor = System::Drawing::Color::FromArgb(87, 83, 78);
			this->lblTestResult->Text = (m_native != nullptr && !m_native->draftHist.empty())
				? L"คะแนน: --  (กด ทดสอบกับภาพอื่น… เพื่อตรวจ)"
				: L"คะแนน: --  (เลือก ROI ก่อน แล้วกดทดสอบ)";
			return;
		}

		const bool passed = TestPasses();
		const bool colorOk = m_lastTestScore >= CurrentThreshold();
		System::String^ why = L"";
		if (!passed && colorOk) why = L" — จุดเด่น (ตรา/ลาย) ไม่ตรง";
		if (passed) {
			this->lblTestResult->BackColor = System::Drawing::Color::FromArgb(220, 252, 231);
			this->lblTestResult->ForeColor = System::Drawing::Color::FromArgb(21, 128, 61);
			this->lblTestResult->Text = System::String::Format(L"สี {0:F2}  ·  ผ่าน (ใส่ถูก)", m_lastTestScore);
		}
		else {
			this->lblTestResult->BackColor = System::Drawing::Color::FromArgb(254, 226, 226);
			this->lblTestResult->ForeColor = System::Drawing::Color::FromArgb(185, 28, 28);
			this->lblTestResult->Text = System::String::Format(L"สี {0:F2}  ·  ไม่ผ่าน{1}", m_lastTestScore, why);
		}
		UpdateFeaturesCard();
	}

	void UniformSetupForm::UpdateModeBanner() {
		if (m_cameraActive) {
			this->lblModeBanner->BackColor = System::Drawing::Color::FromArgb(254, 243, 199);
			this->lblModeBanner->ForeColor = System::Drawing::Color::FromArgb(146, 64, 14);
			System::String^ camDesc = (m_native != nullptr)
				? ImageUtils::Utf8ToManaged(CameraManager::describeCamera(m_native->activeCamera))
				: L"กล้องสด";
			this->lblModeBanner->Text = System::String::Format(
				L"  โหมด: กล้องสด ({0}) — กด หยุดภาพ เพื่อจับภาพนิ่งแล้วลาก ROI", camDesc);
		}
		else if (m_native != nullptr && m_native->isTestMode) {
			this->lblModeBanner->BackColor = System::Drawing::Color::FromArgb(238, 242, 255);
			this->lblModeBanner->ForeColor = System::Drawing::Color::FromArgb(55, 48, 163);
			this->lblModeBanner->Text = L"  โหมด: ทดสอบภาพ — ลาก ROI บนเสื้อเพื่อคำนวณคะแนนใหม่ (ค่าอ้างอิงเดิมไม่ถูกแก้)";
		}
		else {
			this->lblModeBanner->BackColor = System::Drawing::Color::FromArgb(254, 252, 232);
			this->lblModeBanner->ForeColor = System::Drawing::Color::FromArgb(133, 77, 14);
			this->lblModeBanner->Text = L"  โหมด: เสื้ออ้างอิง — โหลดภาพหรือเปิดกล้อง แล้วลาก ROI บนเสื้อ";
		}
		this->btnBackToRef->Enabled = (m_native != nullptr && m_native->isTestMode);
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
				// If another form (e.g. Form 1 or Form 3) already loaded uniform_ref.yml into AppState,
				// recover the exact persisted meanBgr from disk when the histogram matches.
				cv::Mat diskHist;
				double diskThreshold = state.threshold;
				cv::Scalar diskMean;
				const std::string ymlPath = ImageUtils::ManagedToUtf8(GetReferenceFilePath());
				if (UniformAnalysis::loadUniformReference(ymlPath, diskHist, diskThreshold, diskMean) &&
					UniformAnalysis::compareUniformHist(m_native->draftHist, diskHist) > 0.9999) {
					m_native->meanBgr = diskMean;
				}
				else {
					m_native->meanBgr = UniformAnalysis::estimateMeanBgrFromHist(m_native->draftHist);
				}

				cv::Mat bgrPx(1, 1, CV_8UC3, m_native->meanBgr);
				cv::Mat hsvPx;
				cv::cvtColor(bgrPx, hsvPx, cv::COLOR_BGR2HSV);
				const cv::Vec3b hsv = hsvPx.at<cv::Vec3b>(0, 0);
				m_native->meanHsv = cv::Scalar(hsv[0], hsv[1], hsv[2]);
				m_native->hasMeanColor = true;
			}
		}

		if (!ShirtFeatures::shared().valid()) {
			ShirtFeatures::load(ImageUtils::ManagedToUtf8(GetFeaturesFilePath()), ShirtFeatures::shared(), ShirtFeatures::settings());
		}
		m_native->draftFeatures = ShirtFeatures::shared();
		this->chkRequireLogo->Checked = ShirtFeatures::settings().requireLogo;
		this->chkRequirePattern->Checked = ShirtFeatures::settings().requirePattern;
		UpdateFeaturesCard();

		const int sliderVal = std::clamp(static_cast<int>(std::lround(state.threshold * 100.0)), 0, 100);
		this->trkThreshold->Value = sliderVal;

		UpdateThresholdDisplay();
		UpdateHistogramPreview();
		UpdateMeanColorDisplay();
		UpdateTestResultBadge();
		UpdateModeBanner();

		if (loadedFromDisk) {
			this->lblRoiStatus->Text = L"โหลดเสื้ออ้างอิงจาก uniform_ref.yml แล้ว — ทดสอบภาพอื่นได้ทันที หรือโหลดภาพใหม่เพื่อตั้งค่าใหม่";
		}
		else if (!m_native->draftHist.empty()) {
			this->lblRoiStatus->Text = L"ใช้เสื้ออ้างอิงที่ตั้งไว้แล้ว — ลาก ROI ใหม่เพื่ออัปเดต หรือทดสอบกับภาพอื่น";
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

		this->openImageDialog->Title = L"เลือกภาพเสื้ออ้างอิง";
		if (this->openImageDialog->ShowDialog(this) != System::Windows::Forms::DialogResult::OK) {
			return;
		}

		cv::Mat img = ImageUtils::LoadImageUnicode(this->openImageDialog->FileName);
		if (img.empty()) {
			MessageBox::Show(this,
				L"เปิดไฟล์ภาพไม่ได้ กรุณาเลือกไฟล์ JPG, PNG หรือ BMP",
				L"โหลดภาพไม่สำเร็จ", MessageBoxButtons::OK, MessageBoxIcon::Error);
			return;
		}

		m_native->refImage = img;
		m_native->refRoi = cv::Rect();
		m_native->isTestMode = false;
		m_isDragging = false;

		UpdateModeBanner();
		UpdateSamplePicture();
		this->lblRoiStatus->Text = System::String::Format(
			L"โหลดภาพแล้ว ({0}×{1}) — ลาก ROI บนเสื้อ (อย่างน้อย {2}×{2} px)",
			img.cols, img.rows, UniformAnalysis::kMinRoiSize);
	}

	System::Void UniformSetupForm::btnCamera_Click(System::Object^ sender, System::EventArgs^ e) {
		if (m_native == nullptr) {
			return;
		}

		if (m_cameraActive) {
			// Freeze current live frame for ROI selection
			StopCamera(true);
			return;
		}

		CameraSelectForm^ dlg = gcnew CameraSelectForm();
		try {
			if (dlg->ShowDialog(this) != System::Windows::Forms::DialogResult::OK) {
				return;
			}

			StopCamera(false);
			CameraManager::CameraOpenResult openRes;
			CameraManager::CameraConfig chosenCfg;
			if (!dlg->TakeOpenedCamera(m_native->cap, openRes, chosenCfg) || openRes.firstFrame.empty()) {
				MessageBox::Show(this,
					L"เปิดกล้องไม่สำเร็จ กรุณาลองใหม่อีกครั้ง",
					L"กล้อง", MessageBoxButtons::OK, MessageBoxIcon::Warning);
				return;
			}

			// Switch back to Reference mode when starting live camera
			m_native->isTestMode = false;
			m_native->refRoi = cv::Rect();
			m_isDragging = false;
			m_native->activeCamera = chosenCfg;
			m_native->refImage = openRes.firstFrame.clone();
			MonitorVision::applyFlip(m_native->refImage); // same orientation as the Monitor view
			m_native->lastGrabSeq = 1;
			m_native->grabber.start(&m_native->cap, openRes.firstFrame);

			UpdateSamplePicture();
			m_cameraActive = true;
			this->btnCamera->Text = L"หยุดภาพ";
			UpdateModeBanner();

			System::String^ desc = ImageUtils::Utf8ToManaged(CameraManager::describeCamera(chosenCfg));
			System::String^ backend = ImageUtils::Utf8ToManaged(openRes.backend);
			this->lblRoiStatus->Text = System::String::Format(
				L"{0} ({1}×{2}, {3}) — จัดเสื้อให้อยู่ในภาพ แล้วกด หยุดภาพ",
				desc, openRes.firstFrame.cols, openRes.firstFrame.rows, backend);
			this->tmrCamera->Interval = 25;
			this->tmrCamera->Start();
		}
		finally {
			delete dlg;
		}
	}

	System::Void UniformSetupForm::tmrCamera_Tick(System::Object^ sender, System::EventArgs^ e) {
		if (m_native == nullptr || !m_cameraActive) {
			return;
		}

		cv::Mat frame;
		unsigned long long seq = 0;
		bool streamLost = false;
		if (!m_native->grabber.fetchLatest(frame, seq, streamLost)) {
			return;
		}

		if (streamLost) {
			StopCamera(true);
			this->lblRoiStatus->Text = L"สัญญาณกล้องขาดหาย — ใช้ภาพล่าสุดลาก ROI ได้ หรือกด เปิดกล้อง เพื่อเชื่อมต่อใหม่";
			return;
		}

		if (seq != m_native->lastGrabSeq && !frame.empty()) {
			m_native->lastGrabSeq = seq;
			MonitorVision::applyFlip(frame); // same orientation as the Monitor view
			m_native->refImage = frame;
			UpdateSamplePicture();
		}
	}

	System::Void UniformSetupForm::picSample_MouseDown(System::Object^ sender, System::Windows::Forms::MouseEventArgs^ e) {
		if (m_native == nullptr || e->Button != System::Windows::Forms::MouseButtons::Left) {
			return;
		}
		if (m_cameraActive) {
			this->lblRoiStatus->Text = L"กด หยุดภาพ ก่อน แล้วจึงลาก ROI";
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
				L"ROI เล็กเกินไป ({0}×{1} px) — ลากอย่างน้อย {2}×{2} px บนเสื้อ",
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
			EvaluateTestFeatures();

			UpdateTestResultBadge();
			this->lblRoiStatus->Text = System::String::Format(
				L"ROI ทดสอบ: ({0}, {1}) {2}×{3} px   ·   คะแนนความเหมือน {4:F3}",
				clampedRect.x, clampedRect.y, clampedRect.width, clampedRect.height, m_lastTestScore);
		}
		else {
			// Compute candidate reference H-S histogram & mean color
			m_native->refRoi = clampedRect;
			m_native->draftHist = UniformAnalysis::calcHsvHist(roiPatch);
			m_native->meanBgr = UniformAnalysis::calcMeanBgr(roiPatch);
			m_native->meanHsv = UniformAnalysis::calcMeanHsv(roiPatch);
			m_native->hasMeanColor = true;
			ShirtFeatures::buildReference(roiPatch, m_native->draftFeatures);
			m_native->refKeypointsPreview = ShirtFeatures::detectKeypointsForPreview(roiPatch);
			for (cv::Point2f& p : m_native->refKeypointsPreview) p += cv::Point2f(static_cast<float>(clampedRect.x), static_cast<float>(clampedRect.y));
			UpdateFeaturesCard();

			// If a test histogram already exists, refresh its score against the new reference
			if (!m_native->testHist.empty()) {
				m_lastTestScore = UniformAnalysis::compareUniformHist(m_native->draftHist, m_native->testHist);
				m_hasTestScore = true;
				EvaluateTestFeatures(); // refresh the colour / logo score against the new reference
			}

			UpdateHistogramPreview();
			UpdateMeanColorDisplay();
			UpdateTestResultBadge();
			this->lblRoiStatus->Text = System::String::Format(
				L"ROI อ้างอิง: ({0}, {1}) {2}×{3} px   ·   ฮิสโตแกรมพร้อม — กด บันทึกเป็นเสื้ออ้างอิง เมื่อพอใจ",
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
			else if (TestPasses()) {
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

			// Distinctive features: gold dots = reference keypoints, white outline = logo found in the test ROI.
			e->Graphics->SmoothingMode = System::Drawing::Drawing2D::SmoothingMode::AntiAlias;
			if (!m_native->isTestMode && !m_isDragging) {
				System::Drawing::SolidBrush^ dot = gcnew System::Drawing::SolidBrush(System::Drawing::Color::FromArgb(230, 202, 138, 4));
				for (const cv::Point2f& p : m_native->refKeypointsPreview) {
					System::Drawing::Rectangle c = ImageUtils::toControlRect(cv::Rect(cvRound(p.x), cvRound(p.y), 1, 1),
						this->picSample->ClientSize, activeImg.size());
					e->Graphics->FillEllipse(dot, c.X - 2, c.Y - 2, 5, 5);
				}
				delete dot;
			}
			if (m_native->isTestMode && m_native->hasTestMatch && m_native->testMatch.logoQuad.size() == 4) {
				array<System::Drawing::Point>^ quad = gcnew array<System::Drawing::Point>(4);
				for (int i = 0; i < 4; ++i) {
					const cv::Point& q = m_native->testMatch.logoQuad[static_cast<size_t>(i)];
					System::Drawing::Rectangle c = ImageUtils::toControlRect(cv::Rect(q.x, q.y, 1, 1), this->picSample->ClientSize, activeImg.size());
					quad[i] = System::Drawing::Point(c.X, c.Y);
				}
				System::Drawing::Pen^ quadPen = gcnew System::Drawing::Pen(System::Drawing::Color::White, 2.5F);
				e->Graphics->DrawPolygon(quadPen, quad);
				delete quadPen;
			}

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
				L"กรุณาเลือก ROI บนภาพเสื้ออ้างอิงก่อน แล้วจึงทดสอบกับภาพอื่น",
				L"ต้องมีเสื้ออ้างอิงก่อน", MessageBoxButtons::OK, MessageBoxIcon::Information);
			return;
		}

		StopCamera(false);

		this->openImageDialog->Title = L"เลือกภาพสำหรับทดสอบ";
		if (this->openImageDialog->ShowDialog(this) != System::Windows::Forms::DialogResult::OK) {
			return;
		}

		cv::Mat testImg = ImageUtils::LoadImageUnicode(this->openImageDialog->FileName);
		if (testImg.empty()) {
			MessageBox::Show(this,
				L"เปิดภาพทดสอบไม่ได้ กรุณาเลือกไฟล์ JPG, PNG หรือ BMP",
				L"โหลดภาพทดสอบไม่สำเร็จ", MessageBoxButtons::OK, MessageBoxIcon::Error);
			return;
		}

		m_native->testImage = testImg;
		m_native->isTestMode = true;
		m_isDragging = false;

		// Automatically locate the matching shirt region via H-S Histogram Backprojection,
		// falling back to center ROI if no matching uniform region is found.
		bool foundShirt = false;
		m_native->testRoi = UniformAnalysis::findBestUniformRoi(testImg, m_native->draftHist, &foundShirt);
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

		EvaluateTestFeatures();
		UpdateModeBanner();
		UpdateTestResultBadge();
		UpdateSamplePicture();
		if (foundShirt) {
			this->lblRoiStatus->Text = System::String::Format(
				L"ภาพทดสอบ ({0}×{1}): พบเสื้อที่ ({2},{3}) {4}×{5} px   ·   คะแนน {6:F3} — ลาก ROI เพื่อปรับเองได้",
				testImg.cols, testImg.rows,
				m_native->testRoi.x, m_native->testRoi.y,
				m_native->testRoi.width, m_native->testRoi.height,
				m_lastTestScore);
		}
		else {
			this->lblRoiStatus->Text = System::String::Format(
				L"ภาพทดสอบ ({0}×{1}): ไม่พบเสื้อที่ตรงกัน จึงประเมินกลางภาพ   ·   คะแนน {2:F3} — ลาก ROI บนเสื้อเพื่อตรวจ",
				testImg.cols, testImg.rows, m_lastTestScore);
		}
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
				L"กลับมาที่ภาพอ้างอิง ({0}×{1})",
				m_native->refImage.cols, m_native->refImage.rows);
		}
		else {
			this->lblRoiStatus->Text = L"กลับสู่โหมดอ้างอิง — โหลดภาพหรือเปิดกล้องเพื่ออัปเดต ROI";
		}
	}

	System::Void UniformSetupForm::btnSaveRef_Click(System::Object^ sender, System::EventArgs^ e) {
		if (m_native == nullptr || m_native->draftHist.empty()) {
			MessageBox::Show(this,
				L"ยังไม่มีฮิสโตแกรมอ้างอิง — โหลดภาพ (หรือเปิดกล้อง) แล้วลาก ROI บนเสื้อก่อน",
				L"บันทึกไม่ได้", MessageBoxButtons::OK, MessageBoxIcon::Warning);
			return;
		}

		const double threshold = CurrentThreshold();
		AppState& state = AppState::get();
		state.refHist = m_native->draftHist.clone();
		state.threshold = threshold;

		const std::string ymlPath = ImageUtils::ManagedToUtf8(GetReferenceFilePath());
		bool savedToDisk = UniformAnalysis::saveUniformReference(
			ymlPath, state.refHist, state.threshold, m_native->meanBgr);
		if (m_native->draftFeatures.valid()) {
			ShirtFeatures::shared() = m_native->draftFeatures; // Monitor picks it up immediately
			savedToDisk = ShirtFeatures::save(ImageUtils::ManagedToUtf8(GetFeaturesFilePath()),
				m_native->draftFeatures, ShirtFeatures::settings()) && savedToDisk;
		}

		if (savedToDisk) {
			this->lblRoiStatus->Text = System::String::Format(
				L"บันทึกเสื้ออ้างอิงแล้ว (Threshold = {0:F2}) — ใช้งานได้ทันทีใน Monitor", threshold);
			MessageBox::Show(this,
				System::String::Format(
					L"บันทึกเสื้ออ้างอิงเรียบร้อย\n\nThreshold: {0:F2}\nบันทึกลง: AppState และ uniform_ref.yml",
					threshold),
				L"บันทึกแล้ว", MessageBoxButtons::OK, MessageBoxIcon::Information);
		}
		else {
			this->lblRoiStatus->Text = System::String::Format(
				L"บันทึกในโปรแกรมแล้ว (Threshold = {0:F2}) แต่เขียนไฟล์ uniform_ref.yml ไม่สำเร็จ", threshold);
			MessageBox::Show(this,
				System::String::Format(
					L"บันทึกในโปรแกรมแล้ว (Threshold: {0:F2})\nแต่เขียนไฟล์ uniform_ref.yml ไม่สำเร็จ",
					threshold),
				L"บันทึกได้บางส่วน", MessageBoxButtons::OK, MessageBoxIcon::Warning);
		}
	}

} // namespace UniformAccessGuard
