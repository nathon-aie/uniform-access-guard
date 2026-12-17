#include "CameraSelectForm.h"
#include "CameraManager.h"
#include "ImageUtils.h"

#pragma managed(push, off)
#include <opencv2/videoio.hpp>
#include <algorithm>
#include <string>
#include <vector>
#pragma managed(pop)

struct CameraSelectNative {
	std::vector<CameraManager::UsbCameraDevice> usbDevices;
	std::vector<CameraManager::IpCameraPreset> ipPresets;
	CameraManager::AsyncCameraOpener opener;

	bool hasOpenedCamera = false;
	cv::VideoCapture openedCap;
	CameraManager::CameraOpenResult openedResult;
	CameraManager::CameraConfig selectedConfig;
};

namespace UniformAccessGuard {

	static Color StatusIdleBg() { return Color::FromArgb(245, 245, 244); }
	static Color StatusIdleFg() { return Color::FromArgb(87, 83, 78); }
	static Color StatusBusyBg() { return Color::FromArgb(254, 243, 199); }
	static Color StatusBusyFg() { return Color::FromArgb(146, 64, 14); }
	static Color StatusOkBg()   { return Color::FromArgb(220, 252, 231); }
	static Color StatusOkFg()   { return Color::FromArgb(21, 128, 61); }
	static Color StatusErrBg()  { return Color::FromArgb(254, 226, 226); }
	static Color StatusErrFg()  { return Color::FromArgb(185, 28, 28); }

	void CameraSelectForm::EnsureNative() {
		if (m_native == nullptr) {
			m_native = new CameraSelectNative();
		}
	}

	void CameraSelectForm::ReleaseNative() {
		if (this->tmrConnectPoll != nullptr) {
			this->tmrConnectPoll->Stop();
		}
		if (m_native != nullptr) {
			m_native->opener.cancel();
			if (m_native->openedCap.isOpened()) {
				m_native->openedCap.release();
			}
			delete m_native;
			m_native = nullptr;
		}
	}

	bool CameraSelectForm::TakeOpenedCamera(cv::VideoCapture& outCap, CameraManager::CameraOpenResult& outResult,
		CameraManager::CameraConfig& outConfig) {
		if (m_native == nullptr || !m_native->hasOpenedCamera || !m_native->openedCap.isOpened()) {
			return false;
		}
		outCap = m_native->openedCap;
		outResult = m_native->openedResult;
		outConfig = m_native->selectedConfig;
		m_native->hasOpenedCamera = false;
		m_native->openedCap = cv::VideoCapture(); // drop dialog reference without releasing caller's handle
		return outCap.isOpened();
	}

	void CameraSelectForm::SaveSnapshot(System::String^ pngPath) {
		Bitmap^ bmp = gcnew Bitmap(this->Width, this->Height);
		this->DrawToBitmap(bmp, System::Drawing::Rectangle(0, 0, this->Width, this->Height));
		bmp->Save(pngPath, System::Drawing::Imaging::ImageFormat::Png);
		delete bmp;
	}

	void CameraSelectForm::SelectModeForTest(bool ipMode) {
		EnsureNative();
		SwitchMode(ipMode);
	}

	void CameraSelectForm::SetStatus(System::String^ text, Color bg, Color fg) {
		this->pnlStatus->ForeColor = bg;
		this->pnlStatus->Invalidate();
		this->lblStatus->BackColor = bg;
		this->lblStatus->ForeColor = fg;
		this->lblStatus->Text = text;
	}

	static void StyleTabButton(Button^ b, bool active) {
		Color darkBg = Color::FromArgb(28, 25, 23);
		Color darkHover = Color::FromArgb(68, 64, 60);
		Color lightBg = Color::White;
		Color lightBorder = Color::FromArgb(214, 211, 209);
		Color lightHover = Color::FromArgb(245, 245, 244);

		if (active) {
			b->BackColor = darkBg;
			b->ForeColor = Color::White;
			b->FlatAppearance->BorderColor = darkBg;
			b->FlatAppearance->MouseOverBackColor = darkHover;
			b->FlatAppearance->MouseDownBackColor = darkHover;
		}
		else {
			b->BackColor = lightBg;
			b->ForeColor = darkBg;
			b->FlatAppearance->BorderColor = lightBorder;
			b->FlatAppearance->MouseOverBackColor = lightHover;
			b->FlatAppearance->MouseDownBackColor = lightHover;
		}
		UiTheme::RefreshButton(b);
	}

	void CameraSelectForm::SwitchMode(bool ipMode) {
		m_isIpMode = ipMode;
		this->pnlUsb->Visible = !ipMode;
		this->pnlIp->Visible = ipMode;
		StyleTabButton(this->btnModeUsb, !ipMode);
		StyleTabButton(this->btnModeIp, ipMode);
	}

	void CameraSelectForm::RefreshUsbDevices(bool preserveSelection) {
		EnsureNative();
		std::string prevPath;
		std::string prevName;
		if (preserveSelection && this->cboUsbDevice->SelectedIndex >= 0 &&
			static_cast<size_t>(this->cboUsbDevice->SelectedIndex) < m_native->usbDevices.size()) {
			const auto& prev = m_native->usbDevices[static_cast<size_t>(this->cboUsbDevice->SelectedIndex)];
			prevPath = prev.devicePath;
			prevName = prev.displayName;
		}

		m_native->usbDevices = CameraManager::enumerateUsbCameras();
		this->cboUsbDevice->Items->Clear();

		if (m_native->usbDevices.empty()) {
			this->cboUsbDevice->Items->Add(L"[#0] ไม่พบรายชื่อกล้อง (ลองเปิดกล้องเริ่มต้น #0)");
			this->cboUsbDevice->SelectedIndex = 0;
			return;
		}

		int selectIdx = 0;
		for (size_t i = 0; i < m_native->usbDevices.size(); ++i) {
			const auto& d = m_native->usbDevices[i];
			System::String^ name = ImageUtils::Utf8ToManaged(d.displayName);
			System::String^ tag = ImageUtils::Utf8ToManaged(CameraManager::cameraTypeLabel(CameraManager::classifyCamera(d)));
			System::String^ label = System::String::Format(L"{0}   ·   {1}", name, tag);
			this->cboUsbDevice->Items->Add(label);

			if (preserveSelection) {
				if (!prevPath.empty() && d.devicePath == prevPath) selectIdx = static_cast<int>(i);
				else if (!prevName.empty() && d.displayName == prevName) selectIdx = static_cast<int>(i);
			}
		}
		this->cboUsbDevice->SelectedIndex = selectIdx;
	}

	void CameraSelectForm::ReloadIpPresets(System::String^ selectNameOrUrl) {
		EnsureNative();
		const CameraManager::CameraSettings settings = CameraManager::getSharedSettings();
		m_native->ipPresets = settings.presets;

		m_suppressPresetEvent = true;
		try {
			this->cboIpPreset->Items->Clear();
			this->cboIpPreset->Items->Add(L"— กรอกใหม่ / กำหนดเอง —");

			const std::string want = (selectNameOrUrl != nullptr) ? ImageUtils::ManagedToUtf8(selectNameOrUrl) : std::string();
			int selectIdx = 0;
			for (size_t i = 0; i < m_native->ipPresets.size(); ++i) {
				const auto& p = m_native->ipPresets[i];
				System::String^ display = ImageUtils::Utf8ToManaged(p.name.empty() ? CameraManager::maskUrlCredentials(p.url) : p.name);
				this->cboIpPreset->Items->Add(display);
				if (!want.empty() && (p.name == want || p.url == want)) {
					selectIdx = static_cast<int>(i) + 1;
				}
			}
			this->cboIpPreset->SelectedIndex = selectIdx;
			this->btnDeletePreset->Enabled = (selectIdx > 0) && !m_busy;
		}
		finally {
			m_suppressPresetEvent = false;
		}
	}

	void CameraSelectForm::ApplySharedSettingsToUi() {
		EnsureNative();
		const CameraManager::CameraSettings settings = CameraManager::getSharedSettings();
		const CameraManager::CameraConfig& last = settings.lastCamera;

		// Match saved USB camera in enumerated list
		if (!m_native->usbDevices.empty()) {
			int matched = -1;
			if (!last.usbDevicePath.empty()) {
				for (size_t i = 0; i < m_native->usbDevices.size(); ++i) {
					if (m_native->usbDevices[i].devicePath == last.usbDevicePath) {
						matched = static_cast<int>(i);
						break;
					}
				}
			}
			if (matched < 0 && !last.usbDeviceName.empty()) {
				for (size_t i = 0; i < m_native->usbDevices.size(); ++i) {
					if (m_native->usbDevices[i].displayName == last.usbDeviceName) {
						matched = static_cast<int>(i);
						break;
					}
				}
			}
			if (matched < 0 && last.usbIndex >= 0 && static_cast<size_t>(last.usbIndex) < m_native->usbDevices.size()) {
				matched = last.usbIndex;
			}
			this->cboUsbDevice->SelectedIndex = (matched >= 0) ? matched : 0;
		}

		const int resIdx = std::clamp(static_cast<int>(last.usbResolution), 0, this->cboUsbRes->Items->Count - 1);
		this->cboUsbRes->SelectedIndex = resIdx;

		// Populate IP fields from lastCamera
		this->txtIpName->Text = ImageUtils::Utf8ToManaged(last.ipName);
		this->txtIpUrl->Text = ImageUtils::Utf8ToManaged(last.ipUrl);
		this->txtIpUser->Text = ImageUtils::Utf8ToManaged(last.ipUsername);
		this->txtIpPass->Text = ImageUtils::Utf8ToManaged(last.ipPassword);
		this->chkRememberPass->Checked = last.ipRememberPassword;
		const int transIdx = std::clamp(static_cast<int>(last.rtspTransport), 0, this->cboRtspTransport->Items->Count - 1);
		this->cboRtspTransport->SelectedIndex = transIdx;

		if (!last.ipUrl.empty()) {
			ReloadIpPresets(ImageUtils::Utf8ToManaged(last.ipName.empty() ? last.ipUrl : last.ipName));
		}

		SwitchMode(false); // webcam-only build: IP camera mode is hidden
	}

	void CameraSelectForm::SetBusyState(bool busy, System::String^ busyText) {
		m_busy = busy;
		this->btnModeUsb->Enabled = !busy;
		this->btnModeIp->Enabled = !busy;
		this->cboUsbDevice->Enabled = !busy;
		this->cboUsbRes->Enabled = !busy;
		this->btnRefreshUsb->Enabled = !busy;
		this->cboIpPreset->Enabled = !busy;
		this->btnSavePreset->Enabled = !busy;
		this->btnDeletePreset->Enabled = !busy && (this->cboIpPreset->SelectedIndex > 0);
		this->txtIpName->Enabled = !busy;
		this->txtIpUrl->Enabled = !busy;
		this->txtIpUser->Enabled = !busy;
		this->txtIpPass->Enabled = !busy;
		this->chkShowPass->Enabled = !busy;
		this->chkRememberPass->Enabled = !busy;
		this->cboRtspTransport->Enabled = !busy;
		this->btnTest->Enabled = !busy;
		this->btnConnect->Enabled = !busy;
		this->btnCancel->Text = busy ? L"หยุดเชื่อมต่อ" : L"ยกเลิก";
		this->UseWaitCursor = busy;

		if (busy && busyText != nullptr) {
			m_animStep = 0;
			SetStatus(busyText, StatusBusyBg(), StatusBusyFg());
		}
	}

	void CameraSelectForm::StartAsyncOperation(bool isConnect) {
		if (m_busy) return;
		EnsureNative();

		CameraManager::CameraConfig cfg = CameraManager::getSharedSettings().lastCamera;
		cfg.kind = m_isIpMode ? CameraManager::CameraKind::Ip : CameraManager::CameraKind::Usb;
		cfg.timeoutMs = 8000;

		if (!m_isIpMode) {
			const int sel = this->cboUsbDevice->SelectedIndex;
			if (sel >= 0 && static_cast<size_t>(sel) < m_native->usbDevices.size()) {
				const auto& d = m_native->usbDevices[static_cast<size_t>(sel)];
				cfg.usbIndex = d.fallbackIndex;
				cfg.msmfIndex = d.msmfIndex;
				cfg.dshowIndex = d.dshowIndex;
				cfg.usbDeviceName = d.displayName;
				cfg.usbDevicePath = d.devicePath;
			}
			else {
				cfg.usbIndex = 0;
				cfg.msmfIndex = -1;
				cfg.dshowIndex = -1;
				cfg.usbDeviceName = "USB Camera #0";
				cfg.usbDevicePath.clear();
			}
			const int resIdx = std::clamp(this->cboUsbRes->SelectedIndex, 0, 3);
			cfg.usbResolution = static_cast<CameraManager::UsbResolution>(resIdx);
		}
		else {
			cfg.ipName = ImageUtils::ManagedToUtf8(this->txtIpName->Text->Trim());
			cfg.ipUrl = ImageUtils::ManagedToUtf8(this->txtIpUrl->Text->Trim());
			cfg.ipUsername = ImageUtils::ManagedToUtf8(this->txtIpUser->Text->Trim());
			cfg.ipPassword = ImageUtils::ManagedToUtf8(this->txtIpPass->Text);
			cfg.ipRememberPassword = this->chkRememberPass->Checked;
			const int transIdx = std::clamp(this->cboRtspTransport->SelectedIndex, 0, 2);
			cfg.rtspTransport = static_cast<CameraManager::RtspTransport>(transIdx);

			std::string validationErr;
			if (!CameraManager::validateIpUrl(cfg.ipUrl, validationErr)) {
				SetStatus(ImageUtils::Utf8ToManaged(validationErr), StatusErrBg(), StatusErrFg());
				this->txtIpUrl->Focus();
				return;
			}
		}

		System::String^ label = isConnect
			? (m_isIpMode ? L"กำลังเชื่อมต่อกล้อง IP… (รอสูงสุด 8 วินาที)" : L"กำลังเปิดกล้อง USB…")
			: (m_isIpMode ? L"กำลังทดสอบการเชื่อมต่อกล้อง IP… (รอสูงสุด 8 วินาที)" : L"กำลังทดสอบกล้อง USB…");
		SetBusyState(true, label);

		m_native->opener.start(cfg, isConnect);
		this->tmrConnectPoll->Start();
	}

	void CameraSelectForm::CancelAsyncOperation() {
		this->tmrConnectPoll->Stop();
		if (m_native != nullptr) {
			m_native->opener.cancel();
		}
		SetBusyState(false, nullptr);
		SetStatus(L"ยกเลิกการเชื่อมต่อแล้ว", StatusIdleBg(), StatusIdleFg());
	}

	// -----------------------------------------------------------------------
	// Events
	// -----------------------------------------------------------------------

	System::Void CameraSelectForm::CameraSelectForm_Load(System::Object^, System::EventArgs^) {
		EnsureNative();
		this->cboUsbRes->SelectedIndex = 0;
		this->cboRtspTransport->SelectedIndex = 0;
		RefreshUsbDevices(false);
		ReloadIpPresets(nullptr);
		ApplySharedSettingsToUi();
		// Webcam-only: hide the IP camera tab and let the USB/Virtual/laptop tab span the row.
		this->btnModeIp->Visible = false;
		this->btnModeUsb->Width = this->btnModeIp->Right - this->btnModeUsb->Left;
		this->btnModeUsb->Text = L"Webcam  ·  USB / กล้องในตัว / OBS Virtual Camera";
		SetStatus(L"พร้อมเชื่อมต่อ — เลือกกล้องแล้วกด ทดสอบการเชื่อมต่อ หรือ เชื่อมต่อ", StatusIdleBg(), StatusIdleFg());
		this->ActiveControl = nullptr;
	}

	System::Void CameraSelectForm::CameraSelectForm_FormClosing(System::Object^, FormClosingEventArgs^) {
		this->tmrConnectPoll->Stop();
		if (m_native != nullptr) {
			m_native->opener.cancel();
			if (this->DialogResult != System::Windows::Forms::DialogResult::OK && m_native->openedCap.isOpened()) {
				m_native->openedCap.release();
				m_native->hasOpenedCamera = false;
			}
		}
	}

	System::Void CameraSelectForm::btnModeUsb_Click(System::Object^, System::EventArgs^) {
		SwitchMode(false);
	}

	System::Void CameraSelectForm::btnModeIp_Click(System::Object^, System::EventArgs^) {
		SwitchMode(true);
	}

	System::Void CameraSelectForm::btnRefreshUsb_Click(System::Object^, System::EventArgs^) {
		RefreshUsbDevices(true);
		const int count = (m_native != nullptr) ? static_cast<int>(m_native->usbDevices.size()) : 0;
		SetStatus(System::String::Format(L"รีเฟรชรายการกล้องแล้ว — พบอุปกรณ์ {0} รายการ", count),
			StatusIdleBg(), StatusIdleFg());
	}

	System::Void CameraSelectForm::cboIpPreset_SelectedIndexChanged(System::Object^, System::EventArgs^) {
		if (m_suppressPresetEvent || m_native == nullptr) return;
		const int idx = this->cboIpPreset->SelectedIndex;
		this->btnDeletePreset->Enabled = (idx > 0) && !m_busy;
		if (idx <= 0) {
			return;
		}
		const size_t pIdx = static_cast<size_t>(idx - 1);
		if (pIdx >= m_native->ipPresets.size()) return;

		const auto& p = m_native->ipPresets[pIdx];
		this->txtIpName->Text = ImageUtils::Utf8ToManaged(p.name);
		this->txtIpUrl->Text = ImageUtils::Utf8ToManaged(p.url);
		this->txtIpUser->Text = ImageUtils::Utf8ToManaged(p.username);
		this->txtIpPass->Text = ImageUtils::Utf8ToManaged(p.password);
		this->chkRememberPass->Checked = p.rememberPassword;
		const int transIdx = std::clamp(static_cast<int>(p.transport), 0, this->cboRtspTransport->Items->Count - 1);
		this->cboRtspTransport->SelectedIndex = transIdx;
		SetStatus(System::String::Format(L"โหลดโปรไฟล์ \"{0}\" แล้ว — กด ทดสอบ หรือ เชื่อมต่อ",
			ImageUtils::Utf8ToManaged(p.name)), StatusIdleBg(), StatusIdleFg());
	}

	System::Void CameraSelectForm::btnSavePreset_Click(System::Object^, System::EventArgs^) {
		const std::string rawUrl = ImageUtils::ManagedToUtf8(this->txtIpUrl->Text->Trim());
		std::string err;
		if (!CameraManager::validateIpUrl(rawUrl, err)) {
			SetStatus(ImageUtils::Utf8ToManaged(err), StatusErrBg(), StatusErrFg());
			this->txtIpUrl->Focus();
			return;
		}

		CameraManager::IpCameraPreset p;
		p.name = ImageUtils::ManagedToUtf8(this->txtIpName->Text->Trim());
		p.url = rawUrl;
		p.username = ImageUtils::ManagedToUtf8(this->txtIpUser->Text->Trim());
		p.password = ImageUtils::ManagedToUtf8(this->txtIpPass->Text);
		p.rememberPassword = this->chkRememberPass->Checked;
		p.transport = static_cast<CameraManager::RtspTransport>(std::clamp(this->cboRtspTransport->SelectedIndex, 0, 2));
		if (p.name.empty()) {
			p.name = CameraManager::maskUrlCredentials(p.url);
		}

		CameraManager::upsertIpPreset(p, true);
		ReloadIpPresets(ImageUtils::Utf8ToManaged(p.name));
		SetStatus(System::String::Format(L"บันทึกโปรไฟล์ \"{0}\" ลง camera_config.yml แล้ว",
			ImageUtils::Utf8ToManaged(p.name)), StatusOkBg(), StatusOkFg());
	}

	System::Void CameraSelectForm::btnDeletePreset_Click(System::Object^, System::EventArgs^) {
		if (m_native == nullptr) return;
		const int idx = this->cboIpPreset->SelectedIndex;
		if (idx <= 0 || static_cast<size_t>(idx - 1) >= m_native->ipPresets.size()) return;

		const auto target = m_native->ipPresets[static_cast<size_t>(idx - 1)];
		CameraManager::removeIpPreset(target.name.empty() ? target.url : target.name, true);
		ReloadIpPresets(nullptr);
		SetStatus(System::String::Format(L"ลบโปรไฟล์ \"{0}\" แล้ว",
			ImageUtils::Utf8ToManaged(target.name)), StatusIdleBg(), StatusIdleFg());
	}

	System::Void CameraSelectForm::chkShowPass_CheckedChanged(System::Object^, System::EventArgs^) {
		this->txtIpPass->UseSystemPasswordChar = !this->chkShowPass->Checked;
	}

	System::Void CameraSelectForm::btnTest_Click(System::Object^, System::EventArgs^) {
		StartAsyncOperation(false);
	}

	System::Void CameraSelectForm::btnConnect_Click(System::Object^, System::EventArgs^) {
		StartAsyncOperation(true);
	}

	System::Void CameraSelectForm::btnCancel_Click(System::Object^, System::EventArgs^) {
		if (m_busy) {
			CancelAsyncOperation();
			return;
		}
		this->DialogResult = System::Windows::Forms::DialogResult::Cancel;
		this->Close();
	}

	System::Void CameraSelectForm::tmrConnectPoll_Tick(System::Object^, System::EventArgs^) {
		if (m_native == nullptr || !m_busy) {
			this->tmrConnectPoll->Stop();
			return;
		}

		cv::VideoCapture cap;
		CameraManager::CameraOpenResult res;
		CameraManager::CameraConfig cfg;
		bool wasConnect = false;
		if (!m_native->opener.pollResult(cap, res, cfg, wasConnect)) {
			++m_animStep;
			if ((m_animStep % 6) == 0) {
				const int dots = (m_animStep / 6) % 4;
				System::String^ base = m_isIpMode
					? L"กำลังเชื่อมต่อกล้อง IP (รอสูงสุด 8 วินาที)"
					: L"กำลังเปิดกล้อง USB / Virtual Camera";
				this->lblStatus->Text = base + gcnew System::String(L'.', dots);
			}
			return;
		}

		this->tmrConnectPoll->Stop();
		SetBusyState(false, nullptr);

		if (!res.ok || res.firstFrame.empty()) {
			System::String^ errMsg = res.errorMessage.empty()
				? L"เชื่อมต่อกล้องไม่สำเร็จ"
				: ImageUtils::Utf8ToManaged(res.errorMessage);
			SetStatus(errMsg, StatusErrBg(), StatusErrFg());
			return;
		}

		System::String^ backendStr = ImageUtils::Utf8ToManaged(res.backend);
		System::String^ fpsPart = (res.measuredFps >= 1.0)
			? System::String::Format(L" · {0:0.0} FPS", res.measuredFps)
			: L"";

		if (!wasConnect) {
			if (cap.isOpened()) cap.release();
			SetStatus(System::String::Format(L"เชื่อมต่อสำเร็จ: {0}×{1}{2} ({3})",
				res.firstFrame.cols, res.firstFrame.rows, fpsPart, backendStr),
				StatusOkBg(), StatusOkFg());
			return;
		}

		// Connect succeeded: persist last camera (and auto-remember IP preset), hand off live capture to caller.
		CameraManager::updateLastCamera(cfg, true);
		if (cfg.kind == CameraManager::CameraKind::Ip) {
			CameraManager::IpCameraPreset p;
			p.name = cfg.ipName.empty() ? CameraManager::maskUrlCredentials(cfg.ipUrl) : cfg.ipName;
			p.url = cfg.ipUrl;
			p.username = cfg.ipUsername;
			p.password = cfg.ipPassword;
			p.rememberPassword = cfg.ipRememberPassword;
			p.transport = cfg.rtspTransport;
			CameraManager::upsertIpPreset(p, true);
		}

		m_native->openedCap = cap;
		m_native->openedResult = res;
		m_native->selectedConfig = cfg;
		m_native->hasOpenedCamera = true;
		this->DialogResult = System::Windows::Forms::DialogResult::OK;
		this->Close();
	}

} // namespace UniformAccessGuard
