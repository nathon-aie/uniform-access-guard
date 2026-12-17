#include "MonitorForm.h"
#include "UniformSetupForm.h"
#include "AlertLogForm.h"
#include "CameraSelectForm.h"
#include "AppState.h"
#include "AlertSystem.h"
#include "UniformAnalysis.h"
#include "MonitorVision.h"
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

	// Converts a Thai/Unicode path to its 8.3 short form so cv::VideoCapture (char* API) can open it.
	ref class NativeMethods abstract sealed {
	public:
		[DllImport("kernel32.dll", CharSet = CharSet::Unicode)]
		static unsigned int GetShortPathNameW(System::String^ longPath, System::Text::StringBuilder^ shortPath, unsigned int bufferLength);
	};

	static std::string ToCapturePath(System::String^ path) {
		System::Text::StringBuilder^ sb = gcnew System::Text::StringBuilder(1024);
		const unsigned int n = NativeMethods::GetShortPathNameW(path, sb, static_cast<unsigned int>(sb->Capacity));
		return ImageUtils::ManagedToUtf8((n > 0 && n < static_cast<unsigned int>(sb->Capacity)) ? sb->ToString() : path);
	}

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
		ShowPlaceholder(L"เลือกแหล่งภาพ (ภาพนิ่ง / วิดีโอ / กล้อง USB หรือ IP) เพื่อเริ่มต้น");
		UpdateButtons();
		UpdateStatus();
		this->ActiveControl = nullptr; // no focus ring until the user presses Tab
	}

	System::Void MonitorForm::MonitorForm_Activated(System::Object^, System::EventArgs^) {
		if (m_native == nullptr) return;
		if (!m_running && !m_native->frame.empty() && !m_native->boxes.empty()) {
			m_native->results = MonitorVision::evaluatePeople(m_native->frame, m_native->boxes, !AppState::get().refHist.empty());
			RenderView();
		}
		UpdateStatus();
	}

	System::Void MonitorForm::MonitorForm_FormClosing(System::Object^, FormClosingEventArgs^) {
		this->tmrFrame->Stop();
		m_running = false;
		ReleaseCapture();
	}

	void MonitorForm::LoadModel() {
		System::String^ path = System::IO::Path::Combine(Application::StartupPath, L"yolov8n.onnx");
		if (!System::IO::File::Exists(path)) {
			this->lblModel->Text = L"โมเดล: ไม่พบ yolov8n.onnx ข้างไฟล์ .exe";
			this->lblModel->ForeColor = Color::FromArgb(185, 28, 28);
			return;
		}
		array<System::Byte>^ bytes = System::IO::File::ReadAllBytes(path);
		std::vector<unsigned char> buffer(static_cast<size_t>(bytes->Length));
		if (bytes->Length > 0) Marshal::Copy(bytes, 0, System::IntPtr(buffer.data()), bytes->Length);
		std::string err;
		if (MonitorVision::loadModel(buffer, err)) {
			this->lblModel->Text = L"โมเดล: YOLOv8n พร้อมใช้งาน";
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
		if (!AppState::get().refHist.empty()) return;
		System::String^ refFile = System::IO::Path::Combine(Application::StartupPath, L"uniform_ref.yml");
		if (!System::IO::File::Exists(refFile)) return;
		cv::Mat hist;
		double threshold = AppState::get().threshold;
		cv::Scalar meanBgr;
		if (UniformAnalysis::loadUniformReference(ImageUtils::ManagedToUtf8(refFile), hist, threshold, meanBgr) && !hist.empty()) {
			AppState::get().refHist = hist;
			AppState::get().threshold = threshold;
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
		this->lblSourceInfo->Text = info;
		if (!m_native->frame.empty()) RenderView();
		UpdateButtons();
		UpdateStatus();
	}

	System::Void MonitorForm::btnImage_Click(System::Object^, System::EventArgs^) {
		if (this->dlgOpenImage->ShowDialog(this) != System::Windows::Forms::DialogResult::OK) return;
		cv::Mat img = ImageUtils::LoadImageUnicode(this->dlgOpenImage->FileName);
		if (img.empty()) {
			MessageBox::Show(this, L"เปิดไฟล์ภาพไม่ได้", L"ภาพนิ่ง", MessageBoxButtons::OK, MessageBoxIcon::Warning);
			return;
		}
		StopRunning(nullptr);
		ReleaseCapture();
		m_native->still = img;
		m_native->frame = img;
		m_native->hasActiveCamera = false;
		m_cameraSourceLabel = nullptr;
		SetSource(SourceKind::Image, System::String::Format(L"ภาพนิ่ง: {0}  ({1}×{2})",
			System::IO::Path::GetFileName(this->dlgOpenImage->FileName), img.cols, img.rows));
	}

	System::Void MonitorForm::btnVideo_Click(System::Object^, System::EventArgs^) {
		if (this->dlgOpenVideo->ShowDialog(this) != System::Windows::Forms::DialogResult::OK) return;
		StopRunning(nullptr);
		ReleaseCapture();
		cv::Mat first;
		if (!m_native->cap.open(ToCapturePath(this->dlgOpenVideo->FileName)) || !m_native->cap.read(first) || first.empty()) {
			ReleaseCapture();
			MessageBox::Show(this, L"เปิดไฟล์วิดีโอไม่ได้ (ตรวจว่ามี opencv_videoio_ffmpeg*.dll ข้างไฟล์ .exe)",
				L"วิดีโอ", MessageBoxButtons::OK, MessageBoxIcon::Warning);
			return;
		}
		m_native->cap.set(cv::CAP_PROP_POS_FRAMES, 0);
		m_native->frame = first;
		m_native->hasActiveCamera = false;
		m_cameraSourceLabel = nullptr;
		const double fps = m_native->cap.get(cv::CAP_PROP_FPS);
		m_videoFps = (fps >= 1.0 && fps <= 120.0) ? fps : 30.0;
		SetSource(SourceKind::Video, System::String::Format(L"วิดีโอ: {0}  ({1}×{2}, {3:0.#} fps)",
			System::IO::Path::GetFileName(this->dlgOpenVideo->FileName), first.cols, first.rows, m_videoFps));
	}

	System::Void MonitorForm::btnCamera_Click(System::Object^, System::EventArgs^) {
		EnsureNative();
		// If Form 1 is currently holding a live camera, release it first so the user can test/reconnect
		// the same USB device (e.g. changing resolution) without self-locking.
		if (m_source == SourceKind::Camera) {
			StopRunning(nullptr);
			ReleaseCapture();
		}

		CameraSelectForm^ dlg = gcnew CameraSelectForm();
		try {
			if (dlg->ShowDialog(this) != System::Windows::Forms::DialogResult::OK) {
				return;
			}

			StopRunning(nullptr);
			ReleaseCapture();

			CameraManager::CameraOpenResult openRes;
			CameraManager::CameraConfig chosenCfg;
			if (!dlg->TakeOpenedCamera(m_native->cap, openRes, chosenCfg) || openRes.firstFrame.empty()) {
				ReleaseCapture();
				MessageBox::Show(this, L"เปิดกล้องไม่สำเร็จ กรุณาลองใหม่อีกครั้ง",
					L"กล้อง", MessageBoxButtons::OK, MessageBoxIcon::Warning);
				return;
			}

			m_native->activeCamera = chosenCfg;
			m_native->hasActiveCamera = true;
			m_native->frame = openRes.firstFrame;

			System::String^ desc = ImageUtils::Utf8ToManaged(CameraManager::describeCamera(chosenCfg));
			System::String^ backend = ImageUtils::Utf8ToManaged(openRes.backend);
			m_cameraSourceLabel = System::String::Format(L"{0}  ({1}×{2}, {3})",
				desc, openRes.firstFrame.cols, openRes.firstFrame.rows, backend);
			SetSource(SourceKind::Camera, m_cameraSourceLabel);
			btnStart_Click(nullptr, nullptr); // live camera starts right away
		}
		finally {
			delete dlg;
		}
	}

	// -----------------------------------------------------------------------
	// Run loop (Async Capture + YOLO Workers for Camera/Video; Timer for Image)
	// -----------------------------------------------------------------------

	System::Void MonitorForm::btnStart_Click(System::Object^, System::EventArgs^) {
		if (m_source == SourceKind::None || m_running) return;
		EnsureNative();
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
			const bool isVideo = (m_source == SourceKind::Video);
			if (!isVideo && !m_native->cap.isOpened() && m_native->hasActiveCamera) {
				CameraManager::CameraOpenResult reopenRes;
				if (!CameraManager::openCamera(m_native->cap, m_native->activeCamera, reopenRes) || reopenRes.firstFrame.empty()) {
					m_running = false;
					UpdateButtons();
					UpdateStatus();
					MessageBox::Show(this,
						reopenRes.errorMessage.empty() ? L"เปิดกล้องใหม่ไม่สำเร็จ" : ImageUtils::Utf8ToManaged(reopenRes.errorMessage),
						L"กล้อง", MessageBoxButtons::OK, MessageBoxIcon::Warning);
					return;
				}
				m_native->frame = reopenRes.firstFrame;
			}
			const cv::Mat seed = isVideo ? cv::Mat() : m_native->frame;
			void* hwnd = this->Handle.ToPointer();
			const CameraManager::CameraConfig* reconnectPtr =
				(!isVideo && m_native->hasActiveCamera && m_native->activeCamera.kind == CameraManager::CameraKind::Ip)
				? &m_native->activeCamera : nullptr;
			m_reconnecting = false;
			m_reconnectAttempt = 0;
			m_native->pipeline.start(&m_native->cap, seed, isVideo, m_videoFps, hwnd, kWmMonitorFrame, reconnectPtr);
		}
		UpdateButtons();
		UpdateStatus();
	}

	System::Void MonitorForm::btnStop_Click(System::Object^, System::EventArgs^) {
		StopRunning(L"หยุดการตรวจแล้ว");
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
				this->lblSourceInfo->Text = System::String::Format(L"สัญญาณ IP ขาด — กำลังเชื่อมต่อใหม่ (ครั้งที่ {0})…", m_reconnectAttempt);
				UpdateStatus();
			}
			return;
		}

		if (snap.captureEnded) {
			StopRunning(m_source == SourceKind::Video ? L"วิดีโอจบแล้ว — กด เริ่มตรวจ เพื่อเล่นใหม่" : L"อ่านภาพจากกล้องไม่ได้");
			if (m_source == SourceKind::Video && m_native->cap.isOpened()) {
				m_native->cap.set(cv::CAP_PROP_POS_FRAMES, 0);
			}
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
			m_native->results = MonitorVision::evaluatePeople(evalFrame, m_native->boxes, !AppState::get().refHist.empty());
		}

		RenderView();

		bool alertTriggered = false;
		if (hasNewDet) {
			// Member 3's alert system: one call per NEW YOLO inference result (preserves real 5-frame flicker guard).
			raiseAlert(m_native->canvas, m_native->results);
			const System::Int64 count = static_cast<System::Int64>(AlertSystem::getEventCount());
			if (count > m_lastEventCount) {
				m_alertFlashUntil = m_clock->ElapsedMilliseconds + 1500;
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
			m_native->boxes = detectPeople(m_native->frame);
			m_native->stillDetected = (m_source == SourceKind::Image) && MonitorVision::isModelLoaded();
		}
		m_native->results = MonitorVision::evaluatePeople(m_native->frame, m_native->boxes, !AppState::get().refHist.empty());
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

		raiseAlert(m_native->canvas, m_native->results);
		const System::Int64 count = static_cast<System::Int64>(AlertSystem::getEventCount());
		if (count > m_lastEventCount) m_alertFlashUntil = m_clock->ElapsedMilliseconds + 1500;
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
			MessageBox::Show(this, L"เลือกแหล่งภาพก่อน แล้วจึงวาดโซนบนภาพ", L"วาดโซน", MessageBoxButtons::OK, MessageBoxIcon::Information);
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
		m_native->draft.clear();
		m_drawingZone = false;
		if (m_running && m_source != SourceKind::Image) {
			if (!m_native->frame.empty()) {
				m_native->results = MonitorVision::evaluatePeople(m_native->frame, m_native->boxes, !AppState::get().refHist.empty());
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
		m_native->draft.clear();
		m_drawingZone = false;
		if (m_running && m_source != SourceKind::Image) {
			if (!m_native->frame.empty()) {
				m_native->results = MonitorVision::evaluatePeople(m_native->frame, m_native->boxes, !AppState::get().refHist.empty());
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
		this->btnStart->Enabled = m_source != SourceKind::None && !m_running;
		this->btnStop->Enabled = m_running;
		this->btnDrawZone->Text = m_drawingZone ? L"✓  ปิดโซน" : L"วาดโซน";
		this->btnClearZone->Enabled = hasZone || m_drawingZone;
		this->picView->Cursor = m_drawingZone ? Cursors::Cross : Cursors::Default;
	}

	void MonitorForm::UpdateStatus() {
		int inZoneCount = 0, okCount = 0, badCount = 0;
		const bool hasRef = !AppState::get().refHist.empty();
		const int total = (m_native != nullptr) ? static_cast<int>(m_native->results.size()) : 0;
		if (m_native != nullptr) {
			for (const PersonResult& pr : m_native->results) {
				if (!pr.inZone) continue;
				++inZoneCount;
				if (!hasRef) continue;
				if (pr.uniformOk) ++okCount; else ++badCount;
			}
		}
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
			this->lblZoneInfo->Text = zonePts >= 3 ? System::String::Format(L"โซนพร้อมใช้งาน: {0} จุด", zonePts) : L"ยังไม่มีโซน";
		}

		if (m_clock != nullptr && m_clock->ElapsedMilliseconds < m_alertFlashUntil) {
			SetChip(this->lblStatusChip, L"ALERT! พบผู้แต่งกายไม่ถูกต้องในโซน", Color::FromArgb(220, 38, 38), Color::White);
		}
		else if (m_drawingZone) {
			SetChip(this->lblStatusChip, L"โหมดวาดโซน — คลิกบนภาพเพื่อเพิ่มจุด", Color::FromArgb(161, 98, 7), Color::White);
		}
		else if (m_running && m_reconnecting) {
			SetChip(this->lblStatusChip,
				System::String::Format(L"กำลังเชื่อมต่อกล้อง IP ใหม่ (ครั้งที่ {0})…", m_reconnectAttempt),
				Color::FromArgb(180, 83, 9), Color::White);
		}
		else if (m_running && badCount > 0) {
			SetChip(this->lblStatusChip, L"พบชุดไม่ถูกต้อง — กำลังยืนยัน", Color::FromArgb(154, 52, 18), Color::White);
		}
		else if (m_running) {
			SetChip(this->lblStatusChip, MonitorVision::isModelLoaded() ? L"กำลังตรวจสอบ" : L"แสดงภาพ (ไม่มีโมเดล)", Color::FromArgb(20, 83, 45), Color::FromArgb(187, 247, 208));
		}
		else if (m_source == SourceKind::None) {
			SetChip(this->lblStatusChip, L"เลือกแหล่งภาพเพื่อเริ่มต้น", Color::FromArgb(41, 37, 36), Color::FromArgb(231, 229, 228));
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
