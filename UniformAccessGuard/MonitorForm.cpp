#include "MonitorForm.h"
#include "UniformSetupForm.h"
#include "AlertLogForm.h"
#include "AppState.h"
#include "AlertSystem.h"
#include "UniformAnalysis.h"
#include "MonitorVision.h"
#include "ShirtFeatures.h"
#include "CameraManager.h"
#include "ImageUtils.h"

#pragma managed(push, off)
#include <opencv2/videoio.hpp>
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <cstring>
#include <deque>
#include <vector>
#pragma managed(pop)

namespace {
	constexpr int kWmMonitorFrame = 0x8065; // WM_APP + 101
}

struct MonitorNative {
	cv::VideoCapture cap;
	MonitorVision::AsyncPipeline pipeline;
	CameraManager::CameraConfig activeCamera;
	bool hasActiveCamera = false;
	CameraManager::AsyncCameraOpener opener;           // opens the webcam off the UI thread
	std::vector<CameraManager::UsbCameraDevice> cameras;
	std::vector<std::string> cameraTags;               // "USB Webcam" / "กล้องในตัว (Laptop)" / "กล้องเสมือน (OBS ฯลฯ)"
	std::vector<cv::Point2f> savedZoneNorm;            // zone.txt, normalized 0..1 so it survives resolution changes
	MonitorVision::PersonTracker tracker;              // stable IDs + smoothed verdicts per person
	std::vector<MonitorVision::Silhouette> silhouettes; // body outlines from YOLOv8n-seg, one per entry of `boxes`
	std::vector<cv::Rect> torsoHints;                  // shirt boxes from YOLOv8n-pose, one per entry of `boxes`
	cv::Mat frame;                       // latest raw frame
	cv::Mat canvas;                      // frame + overlay (also used as alert evidence)
	cv::Mat still;                       // still-image source
	bool stillDetected = false;          // still image: run YOLO once, then reuse boxes
	std::vector<cv::Rect> boxes;
	std::vector<PersonResult> results;
	std::vector<cv::Point> draft;        // zone points while drawing
	cv::Point cursor;
	bool hasCursor = false;
	std::deque<double> renderTimesMs;    // rolling timestamps for exact Display FPS
};

namespace UniformAccessGuard {

	using namespace System::Runtime::InteropServices;

	static void ReplaceImage(PictureBox^ pb, System::Drawing::Image^ img) {
		System::Drawing::Image^ old = pb->Image;
		pb->Image = img;
		if (old != nullptr && old != img) delete old;
	}

	// Copies `m` into a reusable Format24bppRgb Bitmap (zero per-frame Bitmap allocations during streaming).
	static void UpdatePictureFromMat(PictureBox^ pb, System::Drawing::Bitmap^% cachedBmp, const cv::Mat& m) {
		if (m.empty()) return;
		cv::Mat bgr;
		if (m.type() == CV_8UC3) {
			bgr = m;
		}
		else if (m.type() == CV_8UC1) {
			cv::cvtColor(m, bgr, cv::COLOR_GRAY2BGR);
		}
		else if (m.type() == CV_8UC4) {
			cv::cvtColor(m, bgr, cv::COLOR_BGRA2BGR);
		}
		else {
			cv::Mat tmp;
			m.convertTo(tmp, CV_8U);
			if (tmp.channels() == 1) cv::cvtColor(tmp, bgr, cv::COLOR_GRAY2BGR);
			else if (tmp.channels() == 4) cv::cvtColor(tmp, bgr, cv::COLOR_BGRA2BGR);
			else bgr = tmp;
		}

		bool reallocated = false;
		if (cachedBmp == nullptr || cachedBmp->Width != bgr.cols || cachedBmp->Height != bgr.rows) {
			System::Drawing::Bitmap^ fresh = gcnew System::Drawing::Bitmap(
				bgr.cols, bgr.rows, System::Drawing::Imaging::PixelFormat::Format24bppRgb);
			System::Drawing::Image^ old = pb->Image;
			pb->Image = fresh;
			if (old != nullptr && old != cachedBmp) delete old;
			if (cachedBmp != nullptr) delete cachedBmp;
			cachedBmp = fresh;
			reallocated = true;
		}

		System::Drawing::Rectangle rect(0, 0, bgr.cols, bgr.rows);
		System::Drawing::Imaging::BitmapData^ bmpData = cachedBmp->LockBits(
			rect,
			System::Drawing::Imaging::ImageLockMode::WriteOnly,
			System::Drawing::Imaging::PixelFormat::Format24bppRgb);
		try {
			const size_t rowBytes = static_cast<size_t>(bgr.cols) * 3;
			unsigned char* dstBase = static_cast<unsigned char*>(bmpData->Scan0.ToPointer());
			const int dstStride = bmpData->Stride;
			if (bgr.isContinuous() && dstStride == static_cast<int>(rowBytes)) {
				std::memcpy(dstBase, bgr.data, rowBytes * static_cast<size_t>(bgr.rows));
			}
			else {
				for (int y = 0; y < bgr.rows; ++y) {
					std::memcpy(dstBase + static_cast<size_t>(y) * static_cast<size_t>(dstStride),
						bgr.ptr<unsigned char>(y), rowBytes);
				}
			}
		}
		finally {
			cachedBmp->UnlockBits(bmpData);
		}

		if (!reallocated) {
			pb->Invalidate();
		}
	}

	// Status pill in the header: the rounded panel paints the fill, the label sits on top.
	static void SetChip(Label^ chip, System::String^ text, Color back, Color fore) {
		System::String^ full = L"●  " + text;
		if (chip->Text != full) chip->Text = full;
		if (chip->BackColor != back) chip->BackColor = back;
		if (chip->ForeColor != fore) chip->ForeColor = fore;
		if (chip->Parent->ForeColor != back) {
			chip->Parent->ForeColor = back;
			chip->Parent->Invalidate();
		}
	}

	// Opens a form once; a second click brings the existing window (from any owner) to the front.
	template <typename TForm>
	static void ShowSingleForm(Form^ owner) {
		for each (Form^ open in Application::OpenForms) {
			TForm^ existing = dynamic_cast<TForm^>(open);
			if (existing != nullptr && !existing->IsDisposed) {
				if (existing->WindowState == FormWindowState::Minimized) existing->WindowState = FormWindowState::Normal;
				existing->BringToFront();
				existing->Activate();
				return;
			}
		}
		TForm^ form = gcnew TForm();
		form->StartPosition = FormStartPosition::Manual;
		form->Location = Point(owner->Location.X + 48, owner->Location.Y + 48);
		form->Show(owner);
	}

	// -----------------------------------------------------------------------
	// Lifecycle
	// -----------------------------------------------------------------------

	void MonitorForm::EnsureNative() {
		if (m_native == nullptr) m_native = new MonitorNative();
	}

	void MonitorForm::ReleaseCapture() {
		if (m_native != nullptr) {
			m_native->pipeline.stop();
			if (m_native->cap.isOpened()) m_native->cap.release();
		}
	}

	void MonitorForm::ReleaseNative() {
		if (this->tmrFrame != nullptr) this->tmrFrame->Stop();
		ReleaseCapture();
		delete m_native;
		m_native = nullptr;
	}

	void MonitorForm::WndProc(System::Windows::Forms::Message% m) {
		if (m.Msg == kWmMonitorFrame) {
			OnAsyncFrameReady();
			return;
		}
		Form::WndProc(m);
	}

	System::Void MonitorForm::MonitorForm_Load(System::Object^, System::EventArgs^) {
		EnsureNative();
		m_clock = System::Diagnostics::Stopwatch::StartNew();
		AlertLogForm::EnsureAudioBridgeRegistered();
		LoadModel();
		LoadSavedReference();
		m_lastEventCount = static_cast<System::Int64>(AlertSystem::getEventCount());
		LoadZoneFromDisk();
		LoadFlipFromDisk();
		RefreshCameras();
		ShowPlaceholder(L"เลือกกล้องด้านขวา แล้วกด เริ่มตรวจ");
		UpdateButtons();
		UpdateStatus();
		this->ActiveControl = nullptr; // no focus ring until the user presses Tab
	}

	System::Void MonitorForm::MonitorForm_Activated(System::Object^, System::EventArgs^) {
		if (m_native == nullptr) return;
		if (!m_running && !m_native->frame.empty() && !m_native->boxes.empty()) {
			m_native->results = MonitorVision::evaluatePeople(m_native->frame, m_native->boxes, !AppState::get().refHist.empty(), &m_native->silhouettes, &m_native->torsoHints);
			RenderView();
		}
		UpdateStatus();
	}

	System::Void MonitorForm::MonitorForm_FormClosing(System::Object^, FormClosingEventArgs^) {
		this->tmrFrame->Stop();
		this->tmrCameraOpen->Stop();
		if (m_native != nullptr) m_native->opener.cancel();
		m_running = false;
		ReleaseCapture();
	}

	void MonitorForm::LoadModel() {
		// Prefer YOLOv8n-seg (body masks: exact zone contact + shirt pixels only); plain YOLOv8n still works (boxes only).
		System::String^ path = System::IO::Path::Combine(Application::StartupPath, L"yolov8n-seg.onnx");
		if (!System::IO::File::Exists(path)) path = System::IO::Path::Combine(Application::StartupPath, L"yolov8n.onnx");
		if (!System::IO::File::Exists(path)) {
			this->lblModel->Text = L"โมเดล: ไม่พบ yolov8n.onnx ข้างไฟล์ .exe";
			this->lblModel->ForeColor = Color::FromArgb(185, 28, 28);
			return;
		}
		array<System::Byte>^ bytes = nullptr;
		try {
			bytes = System::IO::File::ReadAllBytes(path);
		}
		catch (System::Exception^ ex) { // locked by antivirus / no permission: report instead of crashing on launch
			this->lblModel->Text = L"โมเดล: อ่านไฟล์ไม่ได้";
			this->lblModel->ForeColor = Color::FromArgb(185, 28, 28);
			MessageBox::Show(this, L"อ่าน yolov8n.onnx ไม่ได้:\n" + ex->Message, L"YOLOv8n", MessageBoxButtons::OK, MessageBoxIcon::Error);
			return;
		}
		std::vector<unsigned char> buffer(static_cast<size_t>(bytes->Length));
		if (bytes->Length > 0) Marshal::Copy(bytes, 0, System::IntPtr(buffer.data()), bytes->Length);
		std::string err;
		if (MonitorVision::loadModel(buffer, err)) {
			// Optional pose model: shirt box between the shoulders and hips.
			System::String^ posePath = System::IO::Path::Combine(Application::StartupPath, L"yolov8n-pose.onnx");
			if (System::IO::File::Exists(posePath)) {
				try {
					array<System::Byte>^ pb = System::IO::File::ReadAllBytes(posePath);
					std::vector<unsigned char> pbuf(static_cast<size_t>(pb->Length));
					if (pb->Length > 0) Marshal::Copy(pb, 0, System::IntPtr(pbuf.data()), pb->Length);
					std::string perr;
					MonitorVision::loadPoseModel(pbuf, perr); // failure = shirt box from the body mask instead
				}
				catch (System::Exception^) {
				}
			}
			this->lblModel->Text = System::String::Format(L"โมเดล: {0}{1} พร้อมใช้งาน",
				MonitorVision::isSegModel() ? L"YOLOv8n-seg" : L"YOLOv8n", MonitorVision::isPoseLoaded() ? L" + pose" : L"");
			this->lblModel->ForeColor = Color::FromArgb(21, 128, 61);
		}
		else {
			this->lblModel->Text = L"โมเดล: โหลดไม่สำเร็จ";
			this->lblModel->ForeColor = Color::FromArgb(185, 28, 28);
			MessageBox::Show(this, L"โหลด yolov8n.onnx ไม่สำเร็จ:\n" + gcnew System::String(err.c_str()),
				L"YOLOv8n", MessageBoxButtons::OK, MessageBoxIcon::Error);
		}
	}

	// Same behaviour as Form 3: pick up the last saved shirt reference so monitoring works right away.
	void MonitorForm::LoadSavedReference() {
		if (!ShirtFeatures::shared().valid()) {
			System::String^ featFile = System::IO::Path::Combine(Application::StartupPath, L"uniform_features.yml");
			if (System::IO::File::Exists(featFile)) {
				ShirtFeatures::load(ImageUtils::ManagedToUtf8(featFile), ShirtFeatures::shared(), ShirtFeatures::settings());
			}
		}
		if (!AppState::get().refHist.empty()) return;
		System::String^ refFile = System::IO::Path::Combine(Application::StartupPath, L"uniform_ref.yml");
		if (!System::IO::File::Exists(refFile)) return;
		cv::Mat hist;
		double threshold = AppState::get().threshold;
		cv::Scalar meanBgr;
		if (UniformAnalysis::loadUniformReference(ImageUtils::ManagedToUtf8(refFile), hist, threshold, meanBgr) && !hist.empty()) {
			AppState::get().refHist = hist;
			AppState::get().threshold = threshold;
			// No uniform_features.yml colour signature (older save): build one from the saved mean colour, so
			// black / white / grey shirts are not judged by the noisy H-S histogram.
			if (!ShirtFeatures::shared().colour.valid()) ShirtFeatures::shared().colour = ShirtFeatures::colourFromMeanBgr(meanBgr);
		}
	}

	void MonitorForm::ShowPlaceholder(System::String^ text) {
		Bitmap^ bmp = gcnew Bitmap(1280, 720);
		Graphics^ g = Graphics::FromImage(bmp);
		g->Clear(Color::FromArgb(12, 10, 9));
		g->TextRenderingHint = System::Drawing::Text::TextRenderingHint::ClearTypeGridFit;
		Pen^ grid = gcnew Pen(Color::FromArgb(28, 25, 23), 1.0f);
		for (int x = 0; x < 1280; x += 64) g->DrawLine(grid, x, 0, x, 720);
		for (int y = 0; y < 720; y += 64) g->DrawLine(grid, 0, y, 1280, y);
		System::Drawing::Font^ big = gcnew System::Drawing::Font(L"Segoe UI Light", 28.0f);
		System::Drawing::Font^ small = gcnew System::Drawing::Font(L"Segoe UI", 15.0f);
		StringFormat^ center = gcnew StringFormat();
		center->Alignment = StringAlignment::Center;
		SolidBrush^ titleBrush = gcnew SolidBrush(Color::FromArgb(231, 229, 228));
		SolidBrush^ subBrush = gcnew SolidBrush(Color::FromArgb(168, 162, 158));
		g->DrawString(L"Uniform Access Guard", big, titleBrush, RectangleF(0, 300, 1280, 50), center);
		g->DrawString(text, small, subBrush, RectangleF(0, 360, 1280, 40), center);
		delete subBrush;
		delete titleBrush;
		delete center;
		delete small;
		delete big;
		delete grid;
		delete g;
		m_displayBmp = nullptr;
		ReplaceImage(this->picView, bmp);
	}

	// -----------------------------------------------------------------------
	// Sources
	// -----------------------------------------------------------------------

	void MonitorForm::SetSource(SourceKind kind, System::String^ info) {
		m_source = kind;
		m_native->stillDetected = false;
		m_native->boxes.clear();
		m_native->results.clear();
		m_native->renderTimesMs.clear();
		AlertSystem::resetState();
		m_native->tracker.reset();
		m_native->silhouettes.clear();
		m_native->torsoHints.clear();
		this->lblSourceInfo->Text = info;
		if (!m_native->frame.empty()) RenderView();
		UpdateButtons();
		UpdateStatus();
	}

	// -----------------------------------------------------------------------
	// Webcam picker (USB / laptop built-in / OBS virtual camera)
	// -----------------------------------------------------------------------

	void MonitorForm::RefreshCameras() {
		EnsureNative();
		std::string keepPath = m_native->hasActiveCamera ? m_native->activeCamera.usbDevicePath : std::string();
		std::string keepName = m_native->hasActiveCamera ? m_native->activeCamera.usbDeviceName : std::string();
		if (keepPath.empty() && keepName.empty()) {
			const CameraManager::CameraConfig last = CameraManager::getSharedSettings().lastCamera;
			keepPath = last.usbDevicePath;
			keepName = last.usbDeviceName;
		}

		m_native->cameras = CameraManager::enumerateUsbCameras();
		m_native->cameraTags.clear();
		for (const auto& d : m_native->cameras) {
			m_native->cameraTags.push_back(CameraManager::cameraTypeLabel(CameraManager::classifyCamera(d)));
		}
		if (m_native->cameras.empty()) {
			// Windows did not list any device; still let the user try the default camera index.
			CameraManager::UsbCameraDevice fallback;
			fallback.displayName = "Webcam #0 (ไม่พบรายชื่อจาก Windows)";
			m_native->cameras.push_back(fallback);
			m_native->cameraTags.push_back("ลองเปิดกล้องเริ่มต้น");
		}

		m_suppressCameraEvent = true;
		this->cmbCamera->Items->Clear();
		int select = 0;
		for (size_t i = 0; i < m_native->cameras.size(); ++i) {
			const auto& d = m_native->cameras[i];
			this->cmbCamera->Items->Add(ImageUtils::Utf8ToManaged(d.displayName));
			if ((!keepPath.empty() && d.devicePath == keepPath) || (keepPath.empty() && !keepName.empty() && d.displayName == keepName)) {
				select = static_cast<int>(i);
			}
		}
		this->cmbCamera->SelectedIndex = select;
		m_suppressCameraEvent = false;

		if (!m_running && !m_opening) {
			this->lblSourceInfo->Text = System::String::Format(L"พบกล้อง {0} ตัว — กด เริ่มตรวจ เพื่อเปิด", m_native->cameras.size());
		}
		UpdateButtons();
		UpdateStatus();
	}

	void MonitorForm::BeginOpenSelectedCamera() {
		const int idx = this->cmbCamera->SelectedIndex;
		if (idx < 0 || static_cast<size_t>(idx) >= m_native->cameras.size() || m_opening) return;
		const CameraManager::UsbCameraDevice& d = m_native->cameras[static_cast<size_t>(idx)];

		CameraManager::CameraConfig cfg = CameraManager::getSharedSettings().lastCamera; // keeps the saved resolution
		cfg.kind = CameraManager::CameraKind::Usb;
		cfg.usbIndex = d.fallbackIndex;
		cfg.msmfIndex = d.msmfIndex;
		cfg.dshowIndex = d.dshowIndex;
		cfg.usbDeviceName = d.displayName;
		cfg.usbDevicePath = d.devicePath;

		StopRunning(nullptr);
		ReleaseCapture();
		m_opening = true;
		this->lblSourceInfo->Text = System::String::Format(L"กำลังเปิด {0}…", ImageUtils::Utf8ToManaged(d.displayName));
		m_native->opener.start(cfg, true);
		this->tmrCameraOpen->Start();
		UpdateButtons();
		UpdateStatus();
	}

	System::Void MonitorForm::tmrCameraOpen_Tick(System::Object^, System::EventArgs^) {
		cv::VideoCapture opened;
		CameraManager::CameraOpenResult res;
		CameraManager::CameraConfig cfg;
		bool wasConnect = false;
		if (!m_native->opener.pollResult(opened, res, cfg, wasConnect)) return;
		this->tmrCameraOpen->Stop();
		m_opening = false;

		if (!res.ok || res.firstFrame.empty()) {
			opened.release();
			this->lblSourceInfo->Text = L"เปิดกล้องไม่สำเร็จ — ลองเลือกกล้องตัวอื่น หรือปิดโปรแกรมที่ใช้กล้องอยู่";
			UpdateButtons();
			UpdateStatus();
			MessageBox::Show(this,
				res.errorMessage.empty() ? L"เปิดกล้องไม่สำเร็จ (กล้องอาจถูกใช้งานอยู่ใน Form 2 หรือโปรแกรมอื่น)" : ImageUtils::Utf8ToManaged(res.errorMessage),
				L"กล้อง", MessageBoxButtons::OK, MessageBoxIcon::Warning);
			return;
		}

		m_native->cap = opened;          // VideoCapture copies share one device handle
		opened = cv::VideoCapture();     // drop the local reference without releasing the camera
		m_native->activeCamera = cfg;
		m_native->hasActiveCamera = true;
		const cv::Size previousSize = m_native->frame.size();
		m_native->frame = res.firstFrame.clone();
		if (previousSize.area() > 0 && previousSize != m_native->frame.size() && m_native->savedZoneNorm.size() >= 3) {
			AppState::get().zone.clear(); // new resolution: rebuild the pixel zone from the normalized copy below
		}
		MonitorVision::applyFlip(m_native->frame); // same orientation as the pipeline frames
		CameraManager::updateLastCamera(cfg); // remembered for the next launch and for Form 2
		ApplyPendingZone();

		const int idx = this->cmbCamera->SelectedIndex;
		System::String^ tag = (idx >= 0 && static_cast<size_t>(idx) < m_native->cameraTags.size())
			? ImageUtils::Utf8ToManaged(m_native->cameraTags[static_cast<size_t>(idx)]) : L"Webcam";
		m_cameraSourceLabel = System::String::Format(L"{0}  ·  {1}×{2}  ·  {3}",
			tag, res.firstFrame.cols, res.firstFrame.rows, ImageUtils::Utf8ToManaged(res.backend));
		SetSource(SourceKind::Camera, m_cameraSourceLabel);
		btnStart_Click(nullptr, nullptr); // camera is open: start the capture + YOLO pipeline
	}

	System::Void MonitorForm::cmbCamera_SelectedIndexChanged(System::Object^, System::EventArgs^) {
		if (m_suppressCameraEvent || m_native == nullptr) return;
		if (m_running || m_native->cap.isOpened()) {
			BeginOpenSelectedCamera(); // switch the live view to the newly picked camera
			return;
		}
		this->lblSourceInfo->Text = L"พร้อม — กด เริ่มตรวจ เพื่อเปิดกล้อง";
		UpdateButtons();
	}

	System::Void MonitorForm::btnRefreshCam_Click(System::Object^, System::EventArgs^) {
		RefreshCameras();
	}

	// Two-line-free owner draw: camera name on the left, type tag (USB / laptop / OBS) on the right.
	System::Void MonitorForm::cmbCamera_DrawItem(System::Object^, DrawItemEventArgs^ e) {
		if (e->Index < 0 || m_native == nullptr) return;
		const bool inList = (e->State & DrawItemState::ComboBoxEdit) != DrawItemState::ComboBoxEdit;
		const bool selected = inList && (e->State & DrawItemState::Selected) == DrawItemState::Selected;
		SolidBrush^ back = gcnew SolidBrush(selected ? Color::FromArgb(254, 243, 199) : Color::White);
		e->Graphics->FillRectangle(back, e->Bounds);
		delete back; // owner-draw runs on every hover: don't leave GDI brushes to the finalizer
		System::String^ name = safe_cast<System::String^>(this->cmbCamera->Items[e->Index]);
		System::Drawing::Rectangle r = e->Bounds;
		r.Inflate(-8, 0);
		if (inList && static_cast<size_t>(e->Index) < m_native->cameraTags.size()) {
			System::String^ tag = ImageUtils::Utf8ToManaged(m_native->cameraTags[static_cast<size_t>(e->Index)]);
			TextRenderer::DrawText(e->Graphics, tag, this->lblSourceInfo->Font, r, Color::FromArgb(161, 98, 7),
				TextFormatFlags::Right | TextFormatFlags::VerticalCenter | TextFormatFlags::SingleLine);
			r.Width -= TextRenderer::MeasureText(tag, this->lblSourceInfo->Font).Width + 12;
		}
		TextRenderer::DrawText(e->Graphics, name, this->cmbCamera->Font, r, Color::FromArgb(28, 25, 23),
			TextFormatFlags::Left | TextFormatFlags::VerticalCenter | TextFormatFlags::SingleLine | TextFormatFlags::EndEllipsis);
	}

	// -----------------------------------------------------------------------
	// Restricted zone persistence (<exe>\zone.txt, one "x y" pair per line, normalized to the frame size)
	// -----------------------------------------------------------------------

	void MonitorForm::LoadZoneFromDisk() {
		m_native->savedZoneNorm.clear();
		System::String^ path = System::IO::Path::Combine(Application::StartupPath, L"zone.txt");
		if (!System::IO::File::Exists(path)) return;
		try {
			for each (System::String^ line in System::IO::File::ReadAllLines(path)) {
				array<System::String^>^ parts = line->Split(gcnew array<wchar_t>{ L' ' }, System::StringSplitOptions::RemoveEmptyEntries);
				float x = 0.0f, y = 0.0f;
				if (parts->Length == 2 &&
					System::Single::TryParse(parts[0], System::Globalization::NumberStyles::Float, System::Globalization::CultureInfo::InvariantCulture, x) &&
					System::Single::TryParse(parts[1], System::Globalization::NumberStyles::Float, System::Globalization::CultureInfo::InvariantCulture, y) &&
					x >= 0.0f && x <= 1.0f && y >= 0.0f && y <= 1.0f) {
					m_native->savedZoneNorm.push_back(cv::Point2f(x, y));
				}
			}
		}
		catch (System::Exception^) {
			m_native->savedZoneNorm.clear(); // unreadable file: start without a zone rather than fail
		}
		if (m_native->savedZoneNorm.size() < 3) m_native->savedZoneNorm.clear();
	}

	void MonitorForm::SaveZoneToDisk() {
		System::String^ path = System::IO::Path::Combine(Application::StartupPath, L"zone.txt");
		const std::vector<cv::Point>& zone = AppState::get().zone;
		const cv::Size sz = m_native->frame.size();
		const std::vector<cv::Point2f> keepNorm = m_native->savedZoneNorm;
		m_native->savedZoneNorm.clear();
		System::Text::StringBuilder^ sb = gcnew System::Text::StringBuilder();
		if (zone.size() >= 3 && sz.width > 0 && sz.height > 0) {
			for (const cv::Point& p : zone) {
				m_native->savedZoneNorm.push_back(cv::Point2f(static_cast<float>(p.x) / sz.width, static_cast<float>(p.y) / sz.height));
			}
		}
		else if (zone.empty() && sz.width > 0) {
			m_native->savedZoneNorm.clear(); // zone was cleared on a live frame
		}
		else {
			m_native->savedZoneNorm = keepNorm; // no frame yet: keep (possibly flipped) saved zone
		}
		for (const cv::Point2f& n : m_native->savedZoneNorm) {
			sb->AppendLine(System::String::Format(System::Globalization::CultureInfo::InvariantCulture, L"{0:F5} {1:F5}", n.x, n.y));
		}
		try {
			System::IO::File::WriteAllText(path, sb->ToString());
		}
		catch (System::Exception^) {
			// Read-only install folder: the zone still works for this session.
		}
	}

	// -----------------------------------------------------------------------
	// Flip (mirror) the camera view — shared with Form 2, saved in <exe>\view_flip.txt as "h v"
	// -----------------------------------------------------------------------

	static void MirrorPoints(std::vector<cv::Point>& pts, const cv::Size& sz, bool horizontal) {
		for (cv::Point& p : pts) {
			if (horizontal) p.x = sz.width - 1 - p.x; else p.y = sz.height - 1 - p.y;
		}
	}

	void MonitorForm::LoadFlipFromDisk() {
		System::String^ path = System::IO::Path::Combine(Application::StartupPath, L"view_flip.txt");
		bool h = false, v = false;
		try {
			if (System::IO::File::Exists(path)) {
				array<System::String^>^ parts = System::IO::File::ReadAllText(path)->Split(
					gcnew array<wchar_t>{ L' ', L'\r', L'\n' }, System::StringSplitOptions::RemoveEmptyEntries);
				h = parts->Length > 0 && parts[0] == L"1";
				v = parts->Length > 1 && parts[1] == L"1";
			}
		}
		catch (System::Exception^) {
			// unreadable file: start unflipped
		}
		MonitorVision::setFlip(h, v);
		UpdateFlipButtons();
	}

	void MonitorForm::ToggleFlip(bool horizontal) {
		EnsureNative();
		const bool h = MonitorVision::flipHorizontal() != horizontal;
		const bool v = MonitorVision::flipVertical() != !horizontal;
		MonitorVision::setFlip(h, v);

		// Mirror the zone together with the picture so it keeps covering the same real-world area.
		const cv::Size sz = m_native->frame.size();
		if (!m_native->frame.empty()) {
			MirrorPoints(AppState::get().zone, sz, horizontal);
			MirrorPoints(m_native->draft, sz, horizontal);
			cv::Mat flipped;
			cv::flip(m_native->frame, flipped, horizontal ? 1 : 0); // paused / first frame updates at once
			m_native->frame = flipped;
		}
		for (cv::Point2f& n : m_native->savedZoneNorm) {
			if (horizontal) n.x = 1.0f - n.x; else n.y = 1.0f - n.y;
		}
		SaveZoneToDisk();
		m_native->boxes.clear();   // old boxes are in the old orientation; the next detection refills them
		m_native->results.clear();
		m_native->silhouettes.clear();
		m_native->torsoHints.clear();
		try {
			System::IO::File::WriteAllText(System::IO::Path::Combine(Application::StartupPath, L"view_flip.txt"),
				System::String::Format(L"{0} {1}", h ? 1 : 0, v ? 1 : 0));
		}
		catch (System::Exception^) {
			// read-only folder: flip still applies for this session
		}
		UpdateFlipButtons();
		RenderView();
		UpdateStatus();
	}

	void MonitorForm::UpdateFlipButtons() {
		const Color gold = Color::FromArgb(161, 98, 7), goldHover = Color::FromArgb(133, 77, 14);
		const Color white = Color::White, soft = Color::FromArgb(245, 245, 244), border = Color::FromArgb(214, 211, 209), ink = Color::FromArgb(28, 25, 23);
		const bool h = MonitorVision::flipHorizontal(), v = MonitorVision::flipVertical();
		UiTheme::SetButtonColors(this->btnFlipH, h ? gold : white, h ? goldHover : soft, h ? gold : border, h ? white : ink);
		UiTheme::SetButtonColors(this->btnFlipV, v ? gold : white, v ? goldHover : soft, v ? gold : border, v ? white : ink);
		this->btnFlipH->Text = h ? L"✓  กลับซ้าย-ขวา" : L"↔  กลับซ้าย-ขวา"; // check mark: state is not colour-only
		this->btnFlipV->Text = v ? L"✓  กลับบน-ล่าง" : L"↕  กลับบน-ล่าง";
	}

	System::Void MonitorForm::btnFlipH_Click(System::Object^, System::EventArgs^) {
		ToggleFlip(true);
	}

	System::Void MonitorForm::btnFlipV_Click(System::Object^, System::EventArgs^) {
		ToggleFlip(false);
	}

	// Restores the saved zone onto the current frame size (only when no zone is active yet).
	void MonitorForm::ApplyPendingZone() {
		if (!AppState::get().zone.empty() || m_native->savedZoneNorm.size() < 3 || m_native->frame.empty()) return;
		const cv::Size sz = m_native->frame.size();
		std::vector<cv::Point> zone;
		for (const cv::Point2f& n : m_native->savedZoneNorm) {
			zone.push_back(cv::Point(cvRound(n.x * (sz.width - 1)), cvRound(n.y * (sz.height - 1))));
		}
		AppState::get().zone = zone;
	}

	// -----------------------------------------------------------------------
	// Run loop (Async Capture + YOLO Workers for Camera/Video; Timer for Image)
	// -----------------------------------------------------------------------

	System::Void MonitorForm::btnStart_Click(System::Object^, System::EventArgs^) {
		EnsureNative();
		if (m_running || m_opening) return;
		if (m_source != SourceKind::Image && !m_native->cap.isOpened()) {
			BeginOpenSelectedCamera(); // finishes in tmrCameraOpen_Tick, which calls back here
			return;
		}
		m_running = true;
		m_fps = 0.0;
		m_detFps = 0.0;
		m_lastFrameSeq = 0;
		m_lastDetSeq = 0;
		m_renderedFrames = 0;
		m_lastStatusUpdateMs = 0;
		m_native->renderTimesMs.clear();

		if (m_source == SourceKind::Image) {
			this->tmrFrame->Interval = 100;
			this->tmrFrame->Start();
		}
		else {
			const bool isVideo = false; // webcam-only build
			const cv::Mat seed = isVideo ? cv::Mat() : m_native->frame;
			void* hwnd = this->Handle.ToPointer();
			// Re-open the same camera if it drops (unplugged USB, sleep, driver hiccup). USB indices are
			// cleared so the reconnect finds the device again by its path even if Windows renumbered it.
			CameraManager::CameraConfig reconnectCfg = m_native->activeCamera;
			if (reconnectCfg.kind == CameraManager::CameraKind::Usb && !reconnectCfg.usbDevicePath.empty()) {
				reconnectCfg.msmfIndex = -1;
				reconnectCfg.dshowIndex = -1;
			}
			const CameraManager::CameraConfig* reconnectPtr = (!isVideo && m_native->hasActiveCamera) ? &reconnectCfg : nullptr;
			m_reconnecting = false;
			m_reconnectAttempt = 0;
			m_native->pipeline.start(&m_native->cap, seed, isVideo, m_videoFps, hwnd, kWmMonitorFrame, reconnectPtr);
		}
		UpdateButtons();
		UpdateStatus();
	}

	System::Void MonitorForm::btnStop_Click(System::Object^, System::EventArgs^) {
		StopRunning(L"หยุดแล้ว — ปล่อยกล้องให้ Form 2 หรือโปรแกรมอื่นใช้ได้");
		ReleaseCapture();
		UpdateButtons();
	}

	void MonitorForm::StopRunning(System::String^ reason) {
		this->tmrFrame->Stop();
		if (m_native != nullptr) {
			m_native->pipeline.stop();
		}
		m_running = false;
		m_reconnecting = false;
		m_reconnectAttempt = 0;
		if (reason != nullptr) this->lblSourceInfo->Text = reason;
		UpdateButtons();
		UpdateStatus();
	}

	void MonitorForm::OnAsyncFrameReady() {
		if (!m_running || m_native == nullptr) {
			if (m_native != nullptr) m_native->pipeline.acknowledgeWake();
			return;
		}
		MonitorVision::PipelineFrame snap;
		if (!m_native->pipeline.fetchLatest(snap)) return;

		if (snap.reconnecting) {
			const bool changed = !m_reconnecting || (m_reconnectAttempt != snap.reconnectAttempt);
			m_reconnecting = true;
			m_reconnectAttempt = snap.reconnectAttempt;
			if (changed) {
				this->lblSourceInfo->Text = System::String::Format(L"สัญญาณกล้องขาด — กำลังเชื่อมต่อใหม่อัตโนมัติ (ครั้งที่ {0})… เสียบกล้องกลับได้เลย", m_reconnectAttempt);
				UpdateStatus();
			}
			return;
		}

		if (snap.captureEnded) {
			StopRunning(L"สัญญาณกล้องหาย (ถูกถอดสายหรือโปรแกรมอื่นแย่งใช้) — กด รีเฟรช แล้ว เริ่มตรวจ อีกครั้ง");
			ReleaseCapture();
			UpdateButtons();
			return;
		}

		const bool hasNewFrame = (snap.frameSeq != m_lastFrameSeq && !snap.frame.empty());
		const bool hasNewDet = (snap.detSeq != m_lastDetSeq);
		if (!hasNewFrame && !hasNewDet) return;

		if (m_reconnecting && hasNewFrame) {
			m_reconnecting = false;
			m_reconnectAttempt = 0;
			if (m_cameraSourceLabel != nullptr) {
				this->lblSourceInfo->Text = m_cameraSourceLabel;
			}
			UpdateStatus();
		}

		const double nowMs = m_clock->Elapsed.TotalMilliseconds;
		if (hasNewFrame) {
			m_lastFrameSeq = snap.frameSeq;
			m_native->frame = snap.frame;
			++m_renderedFrames;
			m_native->renderTimesMs.push_back(nowMs);
			while (m_native->renderTimesMs.size() > 2 &&
				(nowMs - m_native->renderTimesMs.front()) > 1000.0) {
				m_native->renderTimesMs.pop_front();
			}
			if (m_native->renderTimesMs.size() >= 2) {
				const double spanMs = m_native->renderTimesMs.back() - m_native->renderTimesMs.front();
				if (spanMs > 1.0) {
					m_fps = (static_cast<double>(m_native->renderTimesMs.size() - 1) * 1000.0) / spanMs;
				}
			}
		}

		if (hasNewDet) {
			m_lastDetSeq = snap.detSeq;
			m_detFps = snap.detFps;
			m_native->boxes = snap.boxes;
			const cv::Mat& evalFrame = !snap.detFrame.empty() ? snap.detFrame : m_native->frame;
			m_native->silhouettes = snap.silhouettes;
			m_native->torsoHints = snap.torsoHints;
			m_native->results = MonitorVision::evaluatePeople(evalFrame, m_native->boxes, !AppState::get().refHist.empty(), &m_native->silhouettes, &m_native->torsoHints);
			m_native->tracker.update(m_native->results); // only on NEW detections, so votes are real samples
		}

		RenderView();

		bool alertTriggered = false;
		if (hasNewDet) {
			// Member 3's alert system: one call per NEW YOLO inference result (preserves real 5-frame flicker guard).
			raiseAlert(MonitorVision::anonymizeForEvidence(m_native->canvas, m_native->results), m_native->results); // stored evidence: heads pixelated (PDPA)
			const System::Int64 count = static_cast<System::Int64>(AlertSystem::getEventCount());
			if (count > m_lastEventCount) {
				m_alertFlashUntil = m_clock->ElapsedMilliseconds + 1500;
				m_lastAlertIsZoneEntry = AlertSystem::getEventKindAt(static_cast<std::size_t>(count - 1)) == AlertSystem::AlertKind::EnteredDangerZone;
				alertTriggered = true;
			}
			m_lastEventCount = count;
		}

		const System::Int64 nowIntMs = m_clock->ElapsedMilliseconds;
		if (alertTriggered || (nowIntMs - m_lastStatusUpdateMs) >= 100) {
			m_lastStatusUpdateMs = nowIntMs;
			UpdateStatus();
		}
	}

	bool MonitorForm::ReadNextFrame() {
		if (m_source == SourceKind::Image) {
			m_native->frame = m_native->still;
			return !m_native->frame.empty();
		}
		cv::Mat next;
		if (!m_native->cap.isOpened() || !m_native->cap.read(next) || next.empty()) return false;
		m_native->frame = next;
		return true;
	}

	void MonitorForm::ProcessFrame() {
		if (m_native->frame.empty()) return;
		if (m_source != SourceKind::Image || !m_native->stillDetected) {
			m_native->boxes = MonitorVision::detectPeopleWithMasks(m_native->frame, &m_native->silhouettes, &m_native->torsoHints);
			m_native->stillDetected = (m_source == SourceKind::Image) && MonitorVision::isModelLoaded();
		}
		m_native->results = MonitorVision::evaluatePeople(m_native->frame, m_native->boxes, !AppState::get().refHist.empty(), &m_native->silhouettes, &m_native->torsoHints);
	}

	System::Void MonitorForm::tmrFrame_Tick(System::Object^, System::EventArgs^) {
		// Used for still-image mode (Camera and Video stream asynchronously via AsyncPipeline).
		if (m_source != SourceKind::Image) return;
		const double t0 = m_clock->Elapsed.TotalMilliseconds;
		if (!ReadNextFrame()) {
			StopRunning(L"อ่านภาพนิ่งไม่ได้");
			return;
		}
		ProcessFrame();
		RenderView();

		raiseAlert(MonitorVision::anonymizeForEvidence(m_native->canvas, m_native->results), m_native->results); // stored evidence: heads pixelated (PDPA)
		const System::Int64 count = static_cast<System::Int64>(AlertSystem::getEventCount());
		if (count > m_lastEventCount) {
			m_alertFlashUntil = m_clock->ElapsedMilliseconds + 1500;
			m_lastAlertIsZoneEntry = AlertSystem::getEventKindAt(static_cast<std::size_t>(count - 1)) == AlertSystem::AlertKind::EnteredDangerZone;
		}
		m_lastEventCount = count;

		const double dt = m_clock->Elapsed.TotalMilliseconds - t0 + this->tmrFrame->Interval;
		const double instFps = dt > 0 ? 1000.0 / dt : 0.0;
		m_fps = (m_fps <= 0.0) ? instFps : m_fps * 0.85 + instFps * 0.15;
		UpdateStatus();
	}

	void MonitorForm::RenderView() {
		if (m_native == nullptr || m_native->frame.empty()) return;
		m_native->frame.copyTo(m_native->canvas);
		MonitorVision::OverlayOptions opt;
		opt.hasReference = !AppState::get().refHist.empty();
		opt.drawingZone = m_drawingZone;
		opt.draftZone = m_native->draft;
		opt.hasCursor = m_native->hasCursor;
		opt.cursor = m_native->cursor;
		MonitorVision::drawOverlay(m_native->canvas, m_native->results, opt);
		UpdatePictureFromMat(this->picView, m_displayBmp, m_native->canvas);
	}

	// -----------------------------------------------------------------------
	// Zone drawing (Mouse Events)
	// -----------------------------------------------------------------------

	System::Void MonitorForm::btnDrawZone_Click(System::Object^, System::EventArgs^) {
		if (m_drawingZone) {
			FinishZone();
			return;
		}
		if (m_native->frame.empty()) {
			MessageBox::Show(this, L"เปิดกล้องก่อน (กด เริ่มตรวจ) แล้วจึงวาดโซนบนภาพ", L"วาดโซน", MessageBoxButtons::OK, MessageBoxIcon::Information);
			return;
		}
		AppState::get().zone.clear();
		m_native->draft.clear();
		m_drawingZone = true;
		RenderView();
		UpdateButtons();
		UpdateStatus();
	}

	System::Void MonitorForm::btnClearZone_Click(System::Object^, System::EventArgs^) {
		AppState::get().zone.clear();
		SaveZoneToDisk();
		m_native->draft.clear();
		m_drawingZone = false;
		if (m_running && m_source != SourceKind::Image) {
			if (!m_native->frame.empty()) {
				m_native->results = MonitorVision::evaluatePeople(m_native->frame, m_native->boxes, !AppState::get().refHist.empty(), &m_native->silhouettes, &m_native->torsoHints);
			}
		}
		else {
			ProcessFrame();
		}
		RenderView();
		UpdateButtons();
		UpdateStatus();
	}

	void MonitorForm::FinishZone() {
		if (m_native->draft.size() < 3) {
			MessageBox::Show(this, L"ต้องมีอย่างน้อย 3 จุดจึงจะปิดรูปหลายเหลี่ยมได้", L"วาดโซน", MessageBoxButtons::OK, MessageBoxIcon::Warning);
			return;
		}
		AppState::get().zone = m_native->draft;
		SaveZoneToDisk();
		m_native->draft.clear();
		m_drawingZone = false;
		if (m_running && m_source != SourceKind::Image) {
			if (!m_native->frame.empty()) {
				m_native->results = MonitorVision::evaluatePeople(m_native->frame, m_native->boxes, !AppState::get().refHist.empty(), &m_native->silhouettes, &m_native->torsoHints);
			}
		}
		else {
			ProcessFrame();
		}
		RenderView();
		UpdateButtons();
		UpdateStatus();
	}

	System::Void MonitorForm::MonitorForm_KeyDown(System::Object^, KeyEventArgs^ e) {
		if (e->KeyCode == Keys::Escape && m_drawingZone) {
			m_native->draft.clear();
			m_drawingZone = false;
			RenderView();
			UpdateButtons();
			UpdateStatus();
		}
	}

	System::Void MonitorForm::picView_MouseDown(System::Object^, MouseEventArgs^ e) {
		if (!m_drawingZone || m_native->frame.empty()) return;
		if (e->Button == System::Windows::Forms::MouseButtons::Left) {
			m_native->draft.push_back(ImageUtils::toImagePoint(e->Location, this->picView->ClientSize, m_native->frame.size()));
			if (!m_running) RenderView();
			UpdateStatus();
		}
		else if (e->Button == System::Windows::Forms::MouseButtons::Right) {
			FinishZone();
		}
	}

	System::Void MonitorForm::picView_MouseMove(System::Object^, MouseEventArgs^ e) {
		if (!m_drawingZone || m_native->frame.empty() || m_native->draft.empty()) return;
		m_native->cursor = ImageUtils::toImagePoint(e->Location, this->picView->ClientSize, m_native->frame.size());
		m_native->hasCursor = true;
		if (!m_running) RenderView();
	}

	System::Void MonitorForm::picView_MouseLeave(System::Object^, System::EventArgs^) {
		if (m_native == nullptr || !m_native->hasCursor) return;
		m_native->hasCursor = false;
		if (!m_running) RenderView();
	}

	// -----------------------------------------------------------------------
	// Status panel
	// -----------------------------------------------------------------------

	void MonitorForm::UpdateButtons() {
		const bool hasZone = !AppState::get().zone.empty();
		const bool hasCamera = m_native != nullptr && !m_native->cameras.empty() && this->cmbCamera->SelectedIndex >= 0;
		this->btnStart->Enabled = !m_running && !m_opening && (hasCamera || m_source == SourceKind::Image);
		this->btnStop->Enabled = m_running || m_opening;
		this->cmbCamera->Enabled = !m_opening;
		this->btnRefreshCam->Enabled = !m_opening;
		this->btnDrawZone->Text = m_drawingZone ? L"✓  ปิดโซน" : L"วาดโซน";
		this->btnClearZone->Enabled = hasZone || m_drawingZone;
		this->picView->Cursor = m_drawingZone ? Cursors::Cross : Cursors::Default;
	}

	void MonitorForm::UpdateStatus() {
		// Shirts are checked for everyone in view; only wrong shirts INSIDE the zone raise alerts.
		int inZoneCount = 0, okCount = 0, badCount = 0, badInZone = 0, badOutside = 0;
		const bool hasRef = !AppState::get().refHist.empty();
		const int total = (m_native != nullptr) ? static_cast<int>(m_native->results.size()) : 0;
		if (m_native != nullptr) {
			for (const PersonResult& pr : m_native->results) {
				if (pr.inZone) ++inZoneCount;
				if (!hasRef) continue;
				if (pr.uniformOk) {
					++okCount;
				}
				else {
					++badCount;
					if (pr.inZone) ++badInZone; else ++badOutside;
				}
			}
		}
		System::String^ breakdown = hasRef
			? System::String::Format(L"ใส่ผิด — ในโซน {0}  ·  นอกโซน {1}", badInZone, badOutside)
			: L"ใส่ผิด — รอตั้งค่าเสื้ออ้างอิงใน Form 2";
		if (this->lblBreakdown->Text != breakdown) this->lblBreakdown->Text = breakdown;
		this->lblBreakdown->ForeColor = badInZone > 0 ? Color::FromArgb(185, 28, 28) : (badOutside > 0 ? Color::FromArgb(194, 65, 12) : Color::FromArgb(68, 64, 60));
		if (total != m_lastTotalCount) {
			this->lblTotalValue->Text = total.ToString();
			m_lastTotalCount = total;
		}
		if (inZoneCount != m_lastInZoneCount) {
			this->lblInZoneValue->Text = inZoneCount.ToString();
			m_lastInZoneCount = inZoneCount;
		}
		if (okCount != m_lastOkCount) {
			this->lblOkValue->Text = okCount.ToString();
			m_lastOkCount = okCount;
		}
		if (badCount != m_lastBadCount) {
			this->lblBadValue->Text = badCount.ToString();
			m_lastBadCount = badCount;
		}

		if (m_running) {
			if (m_source != SourceKind::Image && m_detFps > 0.0) {
				this->lblFps->Text = System::String::Format(L"FPS: {0:0.0}  ·  YOLO {1:0.0} Hz ({2:0} ms)",
					m_fps, m_detFps, MonitorVision::lastInferenceMs());
			}
			else {
				this->lblFps->Text = System::String::Format(L"FPS: {0:0.0}   ·   YOLO {1:0} ms",
					m_fps, MonitorVision::lastInferenceMs());
			}
		}
		else {
			this->lblFps->Text = L"FPS: –";
		}

		if (hasRef) {
			this->lblRef->Text = System::String::Format(L"เสื้ออ้างอิง: พร้อม  (threshold {0:0.00})", AppState::get().threshold);
			this->lblRef->ForeColor = Color::FromArgb(21, 128, 61);
		}
		else {
			this->lblRef->Text = L"เสื้ออ้างอิง: ยังไม่ได้ตั้งค่า (เปิด Form 2)";
			this->lblRef->ForeColor = Color::FromArgb(180, 83, 9);
		}

		const size_t zonePts = AppState::get().zone.size();
		if (m_drawingZone) {
			this->lblZoneInfo->Text = System::String::Format(L"กำลังวาด… {0} จุด  (คลิกขวา = ปิด, Esc = ยกเลิก)", m_native->draft.size());
		}
		else {
			this->lblZoneInfo->Text = zonePts >= 3
				? System::String::Format(L"โซนพร้อมใช้งาน: {0} จุด  ·  เข้าโซนแล้ว {1} คน", zonePts, m_native->tracker.uniqueZoneEntries())
				: L"ยังไม่มีโซน";
		}

		if (m_clock != nullptr && m_clock->ElapsedMilliseconds < m_alertFlashUntil) {
			SetChip(this->lblStatusChip, m_lastAlertIsZoneEntry ? L"ALERT! มีคนเข้าโซนหวงห้าม" : L"ALERT! พบผู้แต่งกายไม่ถูกต้องในโซน",
				Color::FromArgb(220, 38, 38), Color::White);
		}
		else if (m_drawingZone) {
			SetChip(this->lblStatusChip, L"โหมดวาดโซน — คลิกบนภาพเพื่อเพิ่มจุด", Color::FromArgb(161, 98, 7), Color::White);
		}
		else if (m_running && m_reconnecting) {
			SetChip(this->lblStatusChip,
				System::String::Format(L"กำลังเชื่อมต่อกล้อง IP ใหม่ (ครั้งที่ {0})…", m_reconnectAttempt),
				Color::FromArgb(180, 83, 9), Color::White);
		}
		else if (m_opening) {
			SetChip(this->lblStatusChip, L"กำลังเปิดกล้อง…", Color::FromArgb(41, 37, 36), Color::FromArgb(231, 229, 228));
		}
		else if (m_running && badInZone > 0) {
			SetChip(this->lblStatusChip, L"พบชุดไม่ถูกต้องในโซน — กำลังยืนยัน", Color::FromArgb(154, 52, 18), Color::White);
		}
		else if (m_running && badOutside > 0) {
			SetChip(this->lblStatusChip, System::String::Format(L"พบชุดไม่ถูกต้องนอกโซน {0} คน", badOutside), Color::FromArgb(124, 45, 18), Color::FromArgb(254, 215, 170));
		}
		else if (m_running) {
			SetChip(this->lblStatusChip, MonitorVision::isModelLoaded() ? L"กำลังตรวจสอบ" : L"แสดงภาพ (ไม่มีโมเดล)", Color::FromArgb(20, 83, 45), Color::FromArgb(187, 247, 208));
		}
		else if (m_source == SourceKind::None) {
			SetChip(this->lblStatusChip, L"เลือกกล้องแล้วกด เริ่มตรวจ", Color::FromArgb(41, 37, 36), Color::FromArgb(231, 229, 228));
		}
		else {
			SetChip(this->lblStatusChip, L"พร้อม — กด เริ่มตรวจ เพื่อเริ่ม", Color::FromArgb(41, 37, 36), Color::FromArgb(231, 229, 228));
		}
	}

	// -----------------------------------------------------------------------
	// Other forms
	// -----------------------------------------------------------------------

	System::Void MonitorForm::btnOpenSetup_Click(System::Object^, System::EventArgs^) {
		ShowSingleForm<UniformSetupForm>(this);
	}

	System::Void MonitorForm::btnOpenLog_Click(System::Object^, System::EventArgs^) {
		ShowSingleForm<AlertLogForm>(this);
	}

	// -----------------------------------------------------------------------
	// Self-test hooks
	// -----------------------------------------------------------------------

	bool MonitorForm::LoadStillForTest(System::String^ imagePath) {
		EnsureNative();
		cv::Mat img = ImageUtils::LoadImageUnicode(imagePath);
		if (img.empty()) return false;
		m_native->still = img;
		m_native->frame = img;
		m_native->hasActiveCamera = false;
		m_cameraSourceLabel = nullptr;
		SetSource(SourceKind::Image, System::String::Format(L"ภาพนิ่ง: {0}  ({1}×{2})", System::IO::Path::GetFileName(imagePath), img.cols, img.rows));
		ProcessFrame();
		RenderView();
		UpdateStatus();
		return true;
	}

	int MonitorForm::LastPeopleCount() {
		return m_native != nullptr ? static_cast<int>(m_native->results.size()) : 0;
	}

	bool MonitorForm::StartCameraForTest() {
		EnsureNative();
		StopRunning(nullptr);
		ReleaseCapture();
		cv::Mat first;
		std::string backend;
		if (!MonitorVision::openCameraOptimal(m_native->cap, first, backend) || first.empty()) {
			ReleaseCapture();
			return false;
		}
		MonitorVision::applyFlip(first);
		m_native->frame = first;
		SetSource(SourceKind::Camera, System::String::Format(L"Webcam #0  ({0}×{1}, {2})",
			first.cols, first.rows, gcnew System::String(backend.c_str())));
		btnStart_Click(nullptr, nullptr);
		return m_running;
	}

	void MonitorForm::StopForTest() {
		StopRunning(nullptr);
		ReleaseCapture();
	}

	double MonitorForm::CurrentFps() { return m_fps; }
	double MonitorForm::CurrentDetFps() { return m_detFps; }
	unsigned long long MonitorForm::RenderedFrames() { return m_renderedFrames; }
	unsigned long long MonitorForm::CompletedDetections() { return m_lastDetSeq; }

	void MonitorForm::SaveSnapshot(System::String^ pngPath) {
		Bitmap^ bmp = gcnew Bitmap(this->Width, this->Height);
		this->DrawToBitmap(bmp, System::Drawing::Rectangle(0, 0, this->Width, this->Height));
		bmp->Save(pngPath, System::Drawing::Imaging::ImageFormat::Png);
		delete bmp;
	}
}
