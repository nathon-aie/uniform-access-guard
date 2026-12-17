#pragma once

// Shared Camera Selector Dialog for Form 1 (Monitor) and Form 2 (Uniform Setup).
// Supports multi-USB / Virtual Camera selection (with Windows friendly names + resolution)
// and IP Camera (RTSP / HTTP MJPEG) with presets, DPAPI-encrypted passwords, async open & test.
// OpenCV headers stay out of this header so the Windows Forms Designer can open it cleanly.
#include "UiTheme.h"

struct CameraSelectNative;

namespace cv {
	class VideoCapture;
	class Mat;
}

namespace CameraManager {
	struct CameraConfig;
	struct CameraOpenResult;
}

namespace UniformAccessGuard {

	using namespace System;
	using namespace System::ComponentModel;
	using namespace System::Collections;
	using namespace System::Windows::Forms;
	using namespace System::Drawing;

	public ref class CameraSelectForm : public System::Windows::Forms::Form
	{
	public:
		CameraSelectForm(void)
		{
			InitializeComponent();
			UiTheme::Attach(this);
			m_native = nullptr;
			m_isIpMode = false;
			m_busy = false;
			m_animStep = 0;
			m_suppressPresetEvent = false;
		}

		// Moves the already-opened camera capture, first frame, and config to the caller after DialogResult::OK.
		bool TakeOpenedCamera(cv::VideoCapture& outCap, CameraManager::CameraOpenResult& outResult, CameraManager::CameraConfig& outConfig);

		// Used by --camera-dialog-snapshot / --self-test to inspect UI visually or verify layout.
		void SaveSnapshot(System::String^ pngPath);
		void SelectModeForTest(bool ipMode);

	protected:
		~CameraSelectForm()
		{
			this->!CameraSelectForm();
			if (components)
			{
				delete components;
			}
		}

		!CameraSelectForm()
		{
			ReleaseNative();
		}

	private:
		CameraSelectNative* m_native;
		bool m_isIpMode;
		bool m_busy;
		int m_animStep;
		bool m_suppressPresetEvent;

		void EnsureNative();
		void ReleaseNative();
		void RefreshUsbDevices(bool preserveSelection);
		void ReloadIpPresets(System::String^ selectNameOrUrl);
		void ApplySharedSettingsToUi();
		void SwitchMode(bool ipMode);
		void SetBusyState(bool busy, System::String^ busyText);
		void SetStatus(System::String^ text, Color bg, Color fg);
		void StartAsyncOperation(bool isConnect);
		void CancelAsyncOperation();

	private: System::Windows::Forms::Panel^ pnlHeader;
	private: System::Windows::Forms::Label^ lblLogo;
	private: System::Windows::Forms::Label^ lblBrand;
	private: System::Windows::Forms::Label^ lblTitle;
	private: System::Windows::Forms::Panel^ pnlHeaderRule;
	private: System::Windows::Forms::Panel^ pnlBody;
	private: System::Windows::Forms::Button^ btnModeUsb;
	private: System::Windows::Forms::Button^ btnModeIp;
	private: System::Windows::Forms::Panel^ pnlUsb;
	private: System::Windows::Forms::Label^ lblUsbEyebrow;
	private: System::Windows::Forms::Label^ lblUsbHeading;
	private: System::Windows::Forms::Button^ btnRefreshUsb;
	private: System::Windows::Forms::Label^ lblUsbDevice;
	private: System::Windows::Forms::ComboBox^ cboUsbDevice;
	private: System::Windows::Forms::Label^ lblUsbRes;
	private: System::Windows::Forms::ComboBox^ cboUsbRes;
	private: System::Windows::Forms::Label^ lblUsbHint;
	private: System::Windows::Forms::Panel^ pnlIp;
	private: System::Windows::Forms::Label^ lblIpEyebrow;
	private: System::Windows::Forms::Label^ lblIpPreset;
	private: System::Windows::Forms::ComboBox^ cboIpPreset;
	private: System::Windows::Forms::Button^ btnSavePreset;
	private: System::Windows::Forms::Button^ btnDeletePreset;
	private: System::Windows::Forms::Label^ lblIpName;
	private: System::Windows::Forms::TextBox^ txtIpName;
	private: System::Windows::Forms::Label^ lblRtspTransport;
	private: System::Windows::Forms::ComboBox^ cboRtspTransport;
	private: System::Windows::Forms::Label^ lblIpUrl;
	private: System::Windows::Forms::TextBox^ txtIpUrl;
	private: System::Windows::Forms::Label^ lblIpUser;
	private: System::Windows::Forms::TextBox^ txtIpUser;
	private: System::Windows::Forms::Label^ lblIpPass;
	private: System::Windows::Forms::TextBox^ txtIpPass;
	private: System::Windows::Forms::CheckBox^ chkShowPass;
	private: System::Windows::Forms::CheckBox^ chkRememberPass;
	private: System::Windows::Forms::Panel^ pnlStatus;
	private: System::Windows::Forms::Label^ lblStatus;
	private: System::Windows::Forms::Button^ btnTest;
	private: System::Windows::Forms::Button^ btnCancel;
	private: System::Windows::Forms::Button^ btnConnect;
	private: System::Windows::Forms::Timer^ tmrConnectPoll;
	private: System::ComponentModel::IContainer^ components;

#pragma region Windows Form Designer generated code
		void InitializeComponent(void)
		{
			this->components = (gcnew System::ComponentModel::Container());
			this->pnlHeader = (gcnew System::Windows::Forms::Panel());
			this->lblLogo = (gcnew System::Windows::Forms::Label());
			this->lblBrand = (gcnew System::Windows::Forms::Label());
			this->lblTitle = (gcnew System::Windows::Forms::Label());
			this->pnlHeaderRule = (gcnew System::Windows::Forms::Panel());
			this->pnlBody = (gcnew System::Windows::Forms::Panel());
			this->btnModeUsb = (gcnew System::Windows::Forms::Button());
			this->btnModeIp = (gcnew System::Windows::Forms::Button());
			this->pnlUsb = (gcnew System::Windows::Forms::Panel());
			this->lblUsbEyebrow = (gcnew System::Windows::Forms::Label());
			this->lblUsbHeading = (gcnew System::Windows::Forms::Label());
			this->btnRefreshUsb = (gcnew System::Windows::Forms::Button());
			this->lblUsbDevice = (gcnew System::Windows::Forms::Label());
			this->cboUsbDevice = (gcnew System::Windows::Forms::ComboBox());
			this->lblUsbRes = (gcnew System::Windows::Forms::Label());
			this->cboUsbRes = (gcnew System::Windows::Forms::ComboBox());
			this->lblUsbHint = (gcnew System::Windows::Forms::Label());
			this->pnlIp = (gcnew System::Windows::Forms::Panel());
			this->lblIpEyebrow = (gcnew System::Windows::Forms::Label());
			this->lblIpPreset = (gcnew System::Windows::Forms::Label());
			this->cboIpPreset = (gcnew System::Windows::Forms::ComboBox());
			this->btnSavePreset = (gcnew System::Windows::Forms::Button());
			this->btnDeletePreset = (gcnew System::Windows::Forms::Button());
			this->lblIpName = (gcnew System::Windows::Forms::Label());
			this->txtIpName = (gcnew System::Windows::Forms::TextBox());
			this->lblRtspTransport = (gcnew System::Windows::Forms::Label());
			this->cboRtspTransport = (gcnew System::Windows::Forms::ComboBox());
			this->lblIpUrl = (gcnew System::Windows::Forms::Label());
			this->txtIpUrl = (gcnew System::Windows::Forms::TextBox());
			this->lblIpUser = (gcnew System::Windows::Forms::Label());
			this->txtIpUser = (gcnew System::Windows::Forms::TextBox());
			this->lblIpPass = (gcnew System::Windows::Forms::Label());
			this->txtIpPass = (gcnew System::Windows::Forms::TextBox());
			this->chkShowPass = (gcnew System::Windows::Forms::CheckBox());
			this->chkRememberPass = (gcnew System::Windows::Forms::CheckBox());
			this->pnlStatus = (gcnew System::Windows::Forms::Panel());
			this->lblStatus = (gcnew System::Windows::Forms::Label());
			this->btnTest = (gcnew System::Windows::Forms::Button());
			this->btnCancel = (gcnew System::Windows::Forms::Button());
			this->btnConnect = (gcnew System::Windows::Forms::Button());
			this->tmrConnectPoll = (gcnew System::Windows::Forms::Timer(this->components));
			this->pnlHeader->SuspendLayout();
			this->pnlBody->SuspendLayout();
			this->pnlUsb->SuspendLayout();
			this->pnlIp->SuspendLayout();
			this->pnlStatus->SuspendLayout();
			this->SuspendLayout();
			//
			// pnlHeader
			//
			this->pnlHeader->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->pnlHeader->Controls->Add(this->lblLogo);
			this->pnlHeader->Controls->Add(this->lblBrand);
			this->pnlHeader->Controls->Add(this->lblTitle);
			this->pnlHeader->Dock = System::Windows::Forms::DockStyle::Top;
			this->pnlHeader->Location = System::Drawing::Point(0, 0);
			this->pnlHeader->Name = L"pnlHeader";
			this->pnlHeader->Size = System::Drawing::Size(576, 60);
			this->pnlHeader->TabIndex = 0;
			//
			// lblLogo
			//
			this->lblLogo->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->lblLogo->Font = (gcnew System::Drawing::Font(L"Segoe UI", 10.5F, System::Drawing::FontStyle::Bold));
			this->lblLogo->ForeColor = System::Drawing::Color::White;
			this->lblLogo->Location = System::Drawing::Point(20, 12);
			this->lblLogo->Name = L"lblLogo";
			this->lblLogo->Size = System::Drawing::Size(36, 36);
			this->lblLogo->TabIndex = 0;
			this->lblLogo->Text = L"UA";
			this->lblLogo->TextAlign = System::Drawing::ContentAlignment::MiddleCenter;
			//
			// lblBrand
			//
			this->lblBrand->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->lblBrand->Font = (gcnew System::Drawing::Font(L"Segoe UI", 7.5F, System::Drawing::FontStyle::Bold));
			this->lblBrand->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(202)), static_cast<System::Int32>(static_cast<System::Byte>(138)), static_cast<System::Int32>(static_cast<System::Byte>(4)));
			this->lblBrand->Location = System::Drawing::Point(68, 11);
			this->lblBrand->Name = L"lblBrand";
			this->lblBrand->Size = System::Drawing::Size(320, 15);
			this->lblBrand->TabIndex = 1;
			this->lblBrand->Text = L"UNIFORM ACCESS GUARD";
			this->lblBrand->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			//
			// lblTitle
			//
			this->lblTitle->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->lblTitle->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 12.5F, System::Drawing::FontStyle::Regular));
			this->lblTitle->ForeColor = System::Drawing::Color::White;
			this->lblTitle->Location = System::Drawing::Point(67, 27);
			this->lblTitle->Name = L"lblTitle";
			this->lblTitle->Size = System::Drawing::Size(480, 24);
			this->lblTitle->TabIndex = 2;
			this->lblTitle->Text = L"เลือกแหล่งกล้อง  ·  Camera Source";
			this->lblTitle->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			//
			// pnlHeaderRule
			//
			this->pnlHeaderRule->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->pnlHeaderRule->Dock = System::Windows::Forms::DockStyle::Top;
			this->pnlHeaderRule->Location = System::Drawing::Point(0, 60);
			this->pnlHeaderRule->Name = L"pnlHeaderRule";
			this->pnlHeaderRule->Size = System::Drawing::Size(576, 2);
			this->pnlHeaderRule->TabIndex = 1;
			//
			// pnlBody
			//
			this->pnlBody->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->pnlBody->Controls->Add(this->btnModeUsb);
			this->pnlBody->Controls->Add(this->btnModeIp);
			this->pnlBody->Controls->Add(this->pnlUsb);
			this->pnlBody->Controls->Add(this->pnlIp);
			this->pnlBody->Controls->Add(this->pnlStatus);
			this->pnlBody->Controls->Add(this->btnTest);
			this->pnlBody->Controls->Add(this->btnCancel);
			this->pnlBody->Controls->Add(this->btnConnect);
			this->pnlBody->Dock = System::Windows::Forms::DockStyle::Fill;
			this->pnlBody->Location = System::Drawing::Point(0, 62);
			this->pnlBody->Name = L"pnlBody";
			this->pnlBody->Size = System::Drawing::Size(576, 458);
			this->pnlBody->TabIndex = 2;
			//
			// btnModeUsb
			//
			this->btnModeUsb->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->btnModeUsb->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnModeUsb->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->btnModeUsb->FlatAppearance->BorderSize = 1;
			this->btnModeUsb->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->btnModeUsb->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->btnModeUsb->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnModeUsb->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.5F, System::Drawing::FontStyle::Regular));
			this->btnModeUsb->ForeColor = System::Drawing::Color::White;
			this->btnModeUsb->Location = System::Drawing::Point(20, 16);
			this->btnModeUsb->Name = L"btnModeUsb";
			this->btnModeUsb->Size = System::Drawing::Size(264, 40);
			this->btnModeUsb->TabIndex = 0;
			this->btnModeUsb->Text = L"กล้อง USB / Virtual Camera";
			this->btnModeUsb->UseVisualStyleBackColor = false;
			this->btnModeUsb->Click += gcnew System::EventHandler(this, &CameraSelectForm::btnModeUsb_Click);
			//
			// btnModeIp
			//
			this->btnModeIp->BackColor = System::Drawing::Color::White;
			this->btnModeIp->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnModeIp->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(214)), static_cast<System::Int32>(static_cast<System::Byte>(211)), static_cast<System::Int32>(static_cast<System::Byte>(209)));
			this->btnModeIp->FlatAppearance->BorderSize = 1;
			this->btnModeIp->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnModeIp->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnModeIp->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnModeIp->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.5F, System::Drawing::FontStyle::Regular));
			this->btnModeIp->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->btnModeIp->Location = System::Drawing::Point(292, 16);
			this->btnModeIp->Name = L"btnModeIp";
			this->btnModeIp->Size = System::Drawing::Size(264, 40);
			this->btnModeIp->TabIndex = 1;
			this->btnModeIp->Text = L"กล้อง IP (RTSP / HTTP)";
			this->btnModeIp->UseVisualStyleBackColor = false;
			this->btnModeIp->Click += gcnew System::EventHandler(this, &CameraSelectForm::btnModeIp_Click);
			//
			// pnlUsb
			//
			this->pnlUsb->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->pnlUsb->Controls->Add(this->lblUsbEyebrow);
			this->pnlUsb->Controls->Add(this->lblUsbHeading);
			this->pnlUsb->Controls->Add(this->btnRefreshUsb);
			this->pnlUsb->Controls->Add(this->lblUsbDevice);
			this->pnlUsb->Controls->Add(this->cboUsbDevice);
			this->pnlUsb->Controls->Add(this->lblUsbRes);
			this->pnlUsb->Controls->Add(this->cboUsbRes);
			this->pnlUsb->Controls->Add(this->lblUsbHint);
			this->pnlUsb->Location = System::Drawing::Point(20, 68);
			this->pnlUsb->Name = L"pnlUsb";
			this->pnlUsb->Size = System::Drawing::Size(536, 256);
			this->pnlUsb->TabIndex = 2;
			this->pnlUsb->Tag = L"card";
			//
			// lblUsbEyebrow
			//
			this->lblUsbEyebrow->BackColor = System::Drawing::Color::White;
			this->lblUsbEyebrow->Font = (gcnew System::Drawing::Font(L"Segoe UI", 7.5F, System::Drawing::FontStyle::Bold));
			this->lblUsbEyebrow->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->lblUsbEyebrow->Location = System::Drawing::Point(18, 14);
			this->lblUsbEyebrow->Name = L"lblUsbEyebrow";
			this->lblUsbEyebrow->Size = System::Drawing::Size(380, 16);
			this->lblUsbEyebrow->TabIndex = 0;
			this->lblUsbEyebrow->Text = L"USB & VIRTUAL CAMERAS";
			this->lblUsbEyebrow->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			this->lblUsbEyebrow->UseMnemonic = false;
			//
			// lblUsbHeading
			//
			this->lblUsbHeading->BackColor = System::Drawing::Color::White;
			this->lblUsbHeading->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 11.0F, System::Drawing::FontStyle::Regular));
			this->lblUsbHeading->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->lblUsbHeading->Location = System::Drawing::Point(18, 30);
			this->lblUsbHeading->Name = L"lblUsbHeading";
			this->lblUsbHeading->Size = System::Drawing::Size(380, 24);
			this->lblUsbHeading->TabIndex = 1;
			this->lblUsbHeading->Text = L"เลือกกล้องที่เชื่อมต่อกับเครื่อง";
			this->lblUsbHeading->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			//
			// btnRefreshUsb
			//
			this->btnRefreshUsb->BackColor = System::Drawing::Color::White;
			this->btnRefreshUsb->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnRefreshUsb->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(214)), static_cast<System::Int32>(static_cast<System::Byte>(211)), static_cast<System::Int32>(static_cast<System::Byte>(209)));
			this->btnRefreshUsb->FlatAppearance->BorderSize = 1;
			this->btnRefreshUsb->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnRefreshUsb->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnRefreshUsb->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnRefreshUsb->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 8.5F, System::Drawing::FontStyle::Regular));
			this->btnRefreshUsb->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->btnRefreshUsb->Location = System::Drawing::Point(420, 22);
			this->btnRefreshUsb->Name = L"btnRefreshUsb";
			this->btnRefreshUsb->Size = System::Drawing::Size(98, 32);
			this->btnRefreshUsb->TabIndex = 2;
			this->btnRefreshUsb->Text = L"รีเฟรชรายการ";
			this->btnRefreshUsb->UseVisualStyleBackColor = false;
			this->btnRefreshUsb->Click += gcnew System::EventHandler(this, &CameraSelectForm::btnRefreshUsb_Click);
			//
			// lblUsbDevice
			//
			this->lblUsbDevice->BackColor = System::Drawing::Color::White;
			this->lblUsbDevice->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.0F, System::Drawing::FontStyle::Regular));
			this->lblUsbDevice->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->lblUsbDevice->Location = System::Drawing::Point(18, 68);
			this->lblUsbDevice->Name = L"lblUsbDevice";
			this->lblUsbDevice->Size = System::Drawing::Size(500, 20);
			this->lblUsbDevice->TabIndex = 3;
			this->lblUsbDevice->Text = L"อุปกรณ์กล้อง (Webcam / OBS / DroidCam / Iriun)";
			this->lblUsbDevice->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			//
			// cboUsbDevice
			//
			this->cboUsbDevice->DropDownStyle = System::Windows::Forms::ComboBoxStyle::DropDownList;
			this->cboUsbDevice->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.5F, System::Drawing::FontStyle::Regular));
			this->cboUsbDevice->FormattingEnabled = true;
			this->cboUsbDevice->Location = System::Drawing::Point(18, 92);
			this->cboUsbDevice->Name = L"cboUsbDevice";
			this->cboUsbDevice->Size = System::Drawing::Size(500, 24);
			this->cboUsbDevice->TabIndex = 4;
			//
			// lblUsbRes
			//
			this->lblUsbRes->BackColor = System::Drawing::Color::White;
			this->lblUsbRes->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.0F, System::Drawing::FontStyle::Regular));
			this->lblUsbRes->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->lblUsbRes->Location = System::Drawing::Point(18, 132);
			this->lblUsbRes->Name = L"lblUsbRes";
			this->lblUsbRes->Size = System::Drawing::Size(500, 20);
			this->lblUsbRes->TabIndex = 5;
			this->lblUsbRes->Text = L"ความละเอียดภาพ (Resolution)";
			this->lblUsbRes->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			//
			// cboUsbRes
			//
			this->cboUsbRes->DropDownStyle = System::Windows::Forms::ComboBoxStyle::DropDownList;
			this->cboUsbRes->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.5F, System::Drawing::FontStyle::Regular));
			this->cboUsbRes->FormattingEnabled = true;
			this->cboUsbRes->Items->AddRange(gcnew cli::array<System::Object^>(4) {
				L"อัตโนมัติ (แนะนำ: 1280×720 → 640×480 @ 30 FPS)",
				L"Full HD (1920×1080)",
				L"HD (1280×720)",
				L"SD (640×480)"
			});
			this->cboUsbRes->Location = System::Drawing::Point(18, 156);
			this->cboUsbRes->Name = L"cboUsbRes";
			this->cboUsbRes->Size = System::Drawing::Size(500, 24);
			this->cboUsbRes->TabIndex = 6;
			//
			// lblUsbHint
			//
			this->lblUsbHint->BackColor = System::Drawing::Color::White;
			this->lblUsbHint->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.5F, System::Drawing::FontStyle::Regular));
			this->lblUsbHint->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(120)), static_cast<System::Int32>(static_cast<System::Byte>(113)), static_cast<System::Int32>(static_cast<System::Byte>(108)));
			this->lblUsbHint->Location = System::Drawing::Point(18, 196);
			this->lblUsbHint->Name = L"lblUsbHint";
			this->lblUsbHint->Size = System::Drawing::Size(500, 44);
			this->lblUsbHint->TabIndex = 7;
			this->lblUsbHint->Text = L"หมายเหตุ: กล้อง USB 1 ตัวใช้งานพร้อมกันได้ทีละหน้าจอ\r\nหากเปิดค้างไว้ในอีกฟอร์มให้กดหยุดก่อน หรือเลือกกล้องตัวอื่น / กล้อง IP";
			//
			// pnlIp
			//
			this->pnlIp->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->pnlIp->Controls->Add(this->lblIpEyebrow);
			this->pnlIp->Controls->Add(this->lblIpPreset);
			this->pnlIp->Controls->Add(this->cboIpPreset);
			this->pnlIp->Controls->Add(this->btnSavePreset);
			this->pnlIp->Controls->Add(this->btnDeletePreset);
			this->pnlIp->Controls->Add(this->lblIpName);
			this->pnlIp->Controls->Add(this->txtIpName);
			this->pnlIp->Controls->Add(this->lblRtspTransport);
			this->pnlIp->Controls->Add(this->cboRtspTransport);
			this->pnlIp->Controls->Add(this->lblIpUrl);
			this->pnlIp->Controls->Add(this->txtIpUrl);
			this->pnlIp->Controls->Add(this->lblIpUser);
			this->pnlIp->Controls->Add(this->txtIpUser);
			this->pnlIp->Controls->Add(this->lblIpPass);
			this->pnlIp->Controls->Add(this->txtIpPass);
			this->pnlIp->Controls->Add(this->chkShowPass);
			this->pnlIp->Controls->Add(this->chkRememberPass);
			this->pnlIp->Location = System::Drawing::Point(20, 68);
			this->pnlIp->Name = L"pnlIp";
			this->pnlIp->Size = System::Drawing::Size(536, 256);
			this->pnlIp->TabIndex = 3;
			this->pnlIp->Tag = L"card";
			this->pnlIp->Visible = false;
			//
			// lblIpEyebrow
			//
			this->lblIpEyebrow->BackColor = System::Drawing::Color::White;
			this->lblIpEyebrow->Font = (gcnew System::Drawing::Font(L"Segoe UI", 7.5F, System::Drawing::FontStyle::Bold));
			this->lblIpEyebrow->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->lblIpEyebrow->Location = System::Drawing::Point(18, 12);
			this->lblIpEyebrow->Name = L"lblIpEyebrow";
			this->lblIpEyebrow->Size = System::Drawing::Size(500, 16);
			this->lblIpEyebrow->TabIndex = 0;
			this->lblIpEyebrow->Text = L"NETWORK STREAM  ·  RTSP / HTTP MJPEG";
			this->lblIpEyebrow->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			//
			// lblIpPreset
			//
			this->lblIpPreset->BackColor = System::Drawing::Color::White;
			this->lblIpPreset->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 8.5F, System::Drawing::FontStyle::Regular));
			this->lblIpPreset->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->lblIpPreset->Location = System::Drawing::Point(18, 35);
			this->lblIpPreset->Name = L"lblIpPreset";
			this->lblIpPreset->Size = System::Drawing::Size(94, 22);
			this->lblIpPreset->TabIndex = 1;
			this->lblIpPreset->Text = L"โปรไฟล์ที่บันทึก:";
			this->lblIpPreset->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			//
			// cboIpPreset
			//
			this->cboIpPreset->DropDownStyle = System::Windows::Forms::ComboBoxStyle::DropDownList;
			this->cboIpPreset->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F, System::Drawing::FontStyle::Regular));
			this->cboIpPreset->FormattingEnabled = true;
			this->cboIpPreset->Location = System::Drawing::Point(116, 33);
			this->cboIpPreset->Name = L"cboIpPreset";
			this->cboIpPreset->Size = System::Drawing::Size(244, 23);
			this->cboIpPreset->TabIndex = 2;
			this->cboIpPreset->SelectedIndexChanged += gcnew System::EventHandler(this, &CameraSelectForm::cboIpPreset_SelectedIndexChanged);
			//
			// btnSavePreset
			//
			this->btnSavePreset->BackColor = System::Drawing::Color::White;
			this->btnSavePreset->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnSavePreset->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(214)), static_cast<System::Int32>(static_cast<System::Byte>(211)), static_cast<System::Int32>(static_cast<System::Byte>(209)));
			this->btnSavePreset->FlatAppearance->BorderSize = 1;
			this->btnSavePreset->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnSavePreset->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnSavePreset->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnSavePreset->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 8.5F, System::Drawing::FontStyle::Regular));
			this->btnSavePreset->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->btnSavePreset->Location = System::Drawing::Point(368, 30);
			this->btnSavePreset->Name = L"btnSavePreset";
			this->btnSavePreset->Size = System::Drawing::Size(78, 30);
			this->btnSavePreset->TabIndex = 3;
			this->btnSavePreset->Text = L"บันทึก";
			this->btnSavePreset->UseVisualStyleBackColor = false;
			this->btnSavePreset->Click += gcnew System::EventHandler(this, &CameraSelectForm::btnSavePreset_Click);
			//
			// btnDeletePreset
			//
			this->btnDeletePreset->BackColor = System::Drawing::Color::White;
			this->btnDeletePreset->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnDeletePreset->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(214)), static_cast<System::Int32>(static_cast<System::Byte>(211)), static_cast<System::Int32>(static_cast<System::Byte>(209)));
			this->btnDeletePreset->FlatAppearance->BorderSize = 1;
			this->btnDeletePreset->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(254)), static_cast<System::Int32>(static_cast<System::Byte>(226)), static_cast<System::Int32>(static_cast<System::Byte>(226)));
			this->btnDeletePreset->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(254)), static_cast<System::Int32>(static_cast<System::Byte>(242)), static_cast<System::Int32>(static_cast<System::Byte>(242)));
			this->btnDeletePreset->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnDeletePreset->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 8.5F, System::Drawing::FontStyle::Regular));
			this->btnDeletePreset->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(185)), static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(28)));
			this->btnDeletePreset->Location = System::Drawing::Point(452, 30);
			this->btnDeletePreset->Name = L"btnDeletePreset";
			this->btnDeletePreset->Size = System::Drawing::Size(66, 30);
			this->btnDeletePreset->TabIndex = 4;
			this->btnDeletePreset->Text = L"ลบ";
			this->btnDeletePreset->UseVisualStyleBackColor = false;
			this->btnDeletePreset->Click += gcnew System::EventHandler(this, &CameraSelectForm::btnDeletePreset_Click);
			//
			// lblIpName
			//
			this->lblIpName->BackColor = System::Drawing::Color::White;
			this->lblIpName->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.5F, System::Drawing::FontStyle::Regular));
			this->lblIpName->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			this->lblIpName->Location = System::Drawing::Point(18, 68);
			this->lblIpName->Name = L"lblIpName";
			this->lblIpName->Size = System::Drawing::Size(236, 18);
			this->lblIpName->TabIndex = 5;
			this->lblIpName->Text = L"ชื่อกล้อง (ไม่บังคับ เช่น ประตูทางเข้า)";
			//
			// txtIpName
			//
			this->txtIpName->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F, System::Drawing::FontStyle::Regular));
			this->txtIpName->Location = System::Drawing::Point(18, 88);
			this->txtIpName->Name = L"txtIpName";
			this->txtIpName->Size = System::Drawing::Size(236, 23);
			this->txtIpName->TabIndex = 6;
			//
			// lblRtspTransport
			//
			this->lblRtspTransport->BackColor = System::Drawing::Color::White;
			this->lblRtspTransport->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.5F, System::Drawing::FontStyle::Regular));
			this->lblRtspTransport->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			this->lblRtspTransport->Location = System::Drawing::Point(270, 68);
			this->lblRtspTransport->Name = L"lblRtspTransport";
			this->lblRtspTransport->Size = System::Drawing::Size(248, 18);
			this->lblRtspTransport->TabIndex = 7;
			this->lblRtspTransport->Text = L"โปรโตคอล RTSP";
			//
			// cboRtspTransport
			//
			this->cboRtspTransport->DropDownStyle = System::Windows::Forms::ComboBoxStyle::DropDownList;
			this->cboRtspTransport->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F, System::Drawing::FontStyle::Regular));
			this->cboRtspTransport->FormattingEnabled = true;
			this->cboRtspTransport->Items->AddRange(gcnew cli::array<System::Object^>(3) {
				L"TCP (แนะนำ — ภาพนิ่งไม่แตก)",
				L"UDP (หน่วงต่ำ)",
				L"อัตโนมัติ (Auto)"
			});
			this->cboRtspTransport->Location = System::Drawing::Point(270, 88);
			this->cboRtspTransport->Name = L"cboRtspTransport";
			this->cboRtspTransport->Size = System::Drawing::Size(248, 23);
			this->cboRtspTransport->TabIndex = 8;
			//
			// lblIpUrl
			//
			this->lblIpUrl->BackColor = System::Drawing::Color::White;
			this->lblIpUrl->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.5F, System::Drawing::FontStyle::Regular));
			this->lblIpUrl->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			this->lblIpUrl->Location = System::Drawing::Point(18, 122);
			this->lblIpUrl->Name = L"lblIpUrl";
			this->lblIpUrl->Size = System::Drawing::Size(500, 18);
			this->lblIpUrl->TabIndex = 9;
			this->lblIpUrl->Text = L"URL สตรีม (เช่น rtsp://192.168.1.10:554/stream1 หรือ http://192.168.1.20:8080/video)";
			//
			// txtIpUrl
			//
			this->txtIpUrl->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F, System::Drawing::FontStyle::Regular));
			this->txtIpUrl->Location = System::Drawing::Point(18, 142);
			this->txtIpUrl->Name = L"txtIpUrl";
			this->txtIpUrl->Size = System::Drawing::Size(500, 23);
			this->txtIpUrl->TabIndex = 10;
			//
			// lblIpUser
			//
			this->lblIpUser->BackColor = System::Drawing::Color::White;
			this->lblIpUser->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.5F, System::Drawing::FontStyle::Regular));
			this->lblIpUser->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			this->lblIpUser->Location = System::Drawing::Point(18, 174);
			this->lblIpUser->Name = L"lblIpUser";
			this->lblIpUser->Size = System::Drawing::Size(200, 18);
			this->lblIpUser->TabIndex = 11;
			this->lblIpUser->Text = L"ชื่อผู้ใช้ (ไม่บังคับ)";
			//
			// txtIpUser
			//
			this->txtIpUser->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F, System::Drawing::FontStyle::Regular));
			this->txtIpUser->Location = System::Drawing::Point(18, 194);
			this->txtIpUser->Name = L"txtIpUser";
			this->txtIpUser->Size = System::Drawing::Size(200, 23);
			this->txtIpUser->TabIndex = 12;
			//
			// lblIpPass
			//
			this->lblIpPass->BackColor = System::Drawing::Color::White;
			this->lblIpPass->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.5F, System::Drawing::FontStyle::Regular));
			this->lblIpPass->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			this->lblIpPass->Location = System::Drawing::Point(228, 174);
			this->lblIpPass->Name = L"lblIpPass";
			this->lblIpPass->Size = System::Drawing::Size(216, 18);
			this->lblIpPass->TabIndex = 13;
			this->lblIpPass->Text = L"รหัสผ่าน (ไม่บังคับ)";
			//
			// txtIpPass
			//
			this->txtIpPass->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F, System::Drawing::FontStyle::Regular));
			this->txtIpPass->Location = System::Drawing::Point(228, 194);
			this->txtIpPass->Name = L"txtIpPass";
			this->txtIpPass->Size = System::Drawing::Size(216, 23);
			this->txtIpPass->TabIndex = 14;
			this->txtIpPass->UseSystemPasswordChar = true;
			//
			// chkShowPass
			//
			this->chkShowPass->AutoSize = true;
			this->chkShowPass->BackColor = System::Drawing::Color::White;
			this->chkShowPass->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.5F, System::Drawing::FontStyle::Regular));
			this->chkShowPass->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->chkShowPass->Location = System::Drawing::Point(452, 197);
			this->chkShowPass->Name = L"chkShowPass";
			this->chkShowPass->Size = System::Drawing::Size(55, 19);
			this->chkShowPass->TabIndex = 15;
			this->chkShowPass->Text = L"แสดง";
			this->chkShowPass->UseVisualStyleBackColor = false;
			this->chkShowPass->CheckedChanged += gcnew System::EventHandler(this, &CameraSelectForm::chkShowPass_CheckedChanged);
			//
			// chkRememberPass
			//
			this->chkRememberPass->AutoSize = true;
			this->chkRememberPass->BackColor = System::Drawing::Color::White;
			this->chkRememberPass->Checked = true;
			this->chkRememberPass->CheckState = System::Windows::Forms::CheckState::Checked;
			this->chkRememberPass->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.5F, System::Drawing::FontStyle::Regular));
			this->chkRememberPass->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->chkRememberPass->Location = System::Drawing::Point(18, 226);
			this->chkRememberPass->Name = L"chkRememberPass";
			this->chkRememberPass->Size = System::Drawing::Size(268, 19);
			this->chkRememberPass->TabIndex = 16;
			this->chkRememberPass->Text = L"จดจำรหัสผ่าน (เข้ารหัสด้วย Windows DPAPI)";
			this->chkRememberPass->UseVisualStyleBackColor = false;
			//
			// pnlStatus
			//
			this->pnlStatus->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->pnlStatus->Controls->Add(this->lblStatus);
			this->pnlStatus->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->pnlStatus->Location = System::Drawing::Point(20, 336);
			this->pnlStatus->Name = L"pnlStatus";
			this->pnlStatus->Size = System::Drawing::Size(536, 52);
			this->pnlStatus->TabIndex = 4;
			this->pnlStatus->Tag = L"soft";
			//
			// lblStatus
			//
			this->lblStatus->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->lblStatus->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.75F, System::Drawing::FontStyle::Regular));
			this->lblStatus->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			this->lblStatus->Location = System::Drawing::Point(14, 7);
			this->lblStatus->Name = L"lblStatus";
			this->lblStatus->Size = System::Drawing::Size(508, 38);
			this->lblStatus->TabIndex = 0;
			this->lblStatus->Text = L"พร้อมเชื่อมต่อ — เลือกกล้องแล้วกด ทดสอบการเชื่อมต่อ หรือ เชื่อมต่อ";
			this->lblStatus->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			//
			// btnTest
			//
			this->btnTest->BackColor = System::Drawing::Color::White;
			this->btnTest->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnTest->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(214)), static_cast<System::Int32>(static_cast<System::Byte>(211)), static_cast<System::Int32>(static_cast<System::Byte>(209)));
			this->btnTest->FlatAppearance->BorderSize = 1;
			this->btnTest->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnTest->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnTest->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnTest->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.5F, System::Drawing::FontStyle::Regular));
			this->btnTest->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->btnTest->Location = System::Drawing::Point(20, 402);
			this->btnTest->Name = L"btnTest";
			this->btnTest->Size = System::Drawing::Size(168, 40);
			this->btnTest->TabIndex = 5;
			this->btnTest->Text = L"ทดสอบการเชื่อมต่อ";
			this->btnTest->UseVisualStyleBackColor = false;
			this->btnTest->Click += gcnew System::EventHandler(this, &CameraSelectForm::btnTest_Click);
			//
			// btnCancel
			//
			this->btnCancel->BackColor = System::Drawing::Color::White;
			this->btnCancel->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnCancel->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(214)), static_cast<System::Int32>(static_cast<System::Byte>(211)), static_cast<System::Int32>(static_cast<System::Byte>(209)));
			this->btnCancel->FlatAppearance->BorderSize = 1;
			this->btnCancel->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnCancel->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnCancel->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnCancel->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.5F, System::Drawing::FontStyle::Regular));
			this->btnCancel->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			this->btnCancel->Location = System::Drawing::Point(304, 402);
			this->btnCancel->Name = L"btnCancel";
			this->btnCancel->Size = System::Drawing::Size(116, 40);
			this->btnCancel->TabIndex = 6;
			this->btnCancel->Text = L"ยกเลิก";
			this->btnCancel->UseVisualStyleBackColor = false;
			this->btnCancel->Click += gcnew System::EventHandler(this, &CameraSelectForm::btnCancel_Click);
			//
			// btnConnect
			//
			this->btnConnect->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->btnConnect->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnConnect->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->btnConnect->FlatAppearance->BorderSize = 1;
			this->btnConnect->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(133)), static_cast<System::Int32>(static_cast<System::Byte>(77)), static_cast<System::Int32>(static_cast<System::Byte>(14)));
			this->btnConnect->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(133)), static_cast<System::Int32>(static_cast<System::Byte>(77)), static_cast<System::Int32>(static_cast<System::Byte>(14)));
			this->btnConnect->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnConnect->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.5F, System::Drawing::FontStyle::Regular));
			this->btnConnect->ForeColor = System::Drawing::Color::White;
			this->btnConnect->Location = System::Drawing::Point(428, 402);
			this->btnConnect->Name = L"btnConnect";
			this->btnConnect->Size = System::Drawing::Size(128, 40);
			this->btnConnect->TabIndex = 7;
			this->btnConnect->Text = L"เชื่อมต่อ";
			this->btnConnect->UseVisualStyleBackColor = false;
			this->btnConnect->Click += gcnew System::EventHandler(this, &CameraSelectForm::btnConnect_Click);
			//
			// tmrConnectPoll
			//
			this->tmrConnectPoll->Interval = 60;
			this->tmrConnectPoll->Tick += gcnew System::EventHandler(this, &CameraSelectForm::tmrConnectPoll_Tick);
			//
			// CameraSelectForm
			//
			this->AcceptButton = this->btnConnect;
			this->AutoScaleDimensions = System::Drawing::SizeF(6, 13);
			this->AutoScaleMode = System::Windows::Forms::AutoScaleMode::Font;
			this->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->CancelButton = this->btnCancel;
			this->ClientSize = System::Drawing::Size(576, 520);
			this->Controls->Add(this->pnlBody);
			this->Controls->Add(this->pnlHeaderRule);
			this->Controls->Add(this->pnlHeader);
			this->FormBorderStyle = System::Windows::Forms::FormBorderStyle::FixedDialog;
			this->MaximizeBox = false;
			this->MinimizeBox = false;
			this->Name = L"CameraSelectForm";
			this->ShowInTaskbar = false;
			this->StartPosition = System::Windows::Forms::FormStartPosition::CenterParent;
			this->Text = L"เลือกแหล่งกล้อง  ·  Camera Source";
			this->FormClosing += gcnew System::Windows::Forms::FormClosingEventHandler(this, &CameraSelectForm::CameraSelectForm_FormClosing);
			this->Load += gcnew System::EventHandler(this, &CameraSelectForm::CameraSelectForm_Load);
			this->pnlHeader->ResumeLayout(false);
			this->pnlBody->ResumeLayout(false);
			this->pnlUsb->ResumeLayout(false);
			this->pnlIp->ResumeLayout(false);
			this->pnlIp->PerformLayout();
			this->pnlStatus->ResumeLayout(false);
			this->ResumeLayout(false);
		}
#pragma endregion

	private:
		System::Void CameraSelectForm_Load(System::Object^ sender, System::EventArgs^ e);
		System::Void CameraSelectForm_FormClosing(System::Object^ sender, System::Windows::Forms::FormClosingEventArgs^ e);
		System::Void btnModeUsb_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void btnModeIp_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void btnRefreshUsb_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void cboIpPreset_SelectedIndexChanged(System::Object^ sender, System::EventArgs^ e);
		System::Void btnSavePreset_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void btnDeletePreset_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void chkShowPass_CheckedChanged(System::Object^ sender, System::EventArgs^ e);
		System::Void btnTest_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void btnConnect_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void btnCancel_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void tmrConnectPoll_Tick(System::Object^ sender, System::EventArgs^ e);
	};

} // namespace UniformAccessGuard
