#pragma once

// Form 1: Monitor (Member 1) — webcam picker (USB / laptop built-in / OBS virtual), YOLOv8n people detection,
// restricted-zone drawing with the mouse, uniform check for everyone in view, and live status. Logic lives in MonitorForm.cpp.
// OpenCV stays out of this header (forward declaration) so the Windows Forms Designer can open it.
#include "UiTheme.h"

struct MonitorNative;

namespace UniformAccessGuard {

	using namespace System;
	using namespace System::ComponentModel;
	using namespace System::Collections;
	using namespace System::Windows::Forms;
	using namespace System::Data;
	using namespace System::Drawing;

	public ref class MonitorForm : public System::Windows::Forms::Form
	{
	public:
		enum class SourceKind { None, Image, Video, Camera };

		MonitorForm(void)
		{
			InitializeComponent();
			UiTheme::Attach(this);
			m_native = nullptr;
			m_source = SourceKind::None;
			m_running = false;
			m_opening = false;
			m_suppressCameraEvent = false;
			m_lastAlertIsZoneEntry = false;
			m_drawingZone = false;
			m_reconnecting = false;
			m_reconnectAttempt = 0;
			m_cameraSourceLabel = nullptr;
			m_fps = 0.0;
			m_detFps = 0.0;
			m_videoFps = 30.0;
			m_lastFrameSeq = 0;
			m_lastDetSeq = 0;
			m_renderedFrames = 0;
			m_alertFlashUntil = 0;
			m_lastEventCount = 0;
			m_lastStatusUpdateMs = 0;
			m_lastTotalCount = -1;
			m_lastInZoneCount = -1;
			m_lastOkCount = -1;
			m_lastBadCount = -1;
			m_displayBmp = nullptr;
		}

		// Used by --self-test / --bench-camera: renders the current UI into a PNG or benchmarks live camera FPS.
		void SaveSnapshot(System::String^ pngPath);
		bool LoadStillForTest(System::String^ imagePath);
		bool StartCameraForTest();
		void StopForTest();
		int LastPeopleCount();
		double CurrentFps();
		double CurrentDetFps();
		unsigned long long RenderedFrames();
		unsigned long long CompletedDetections();

	protected:
		~MonitorForm()
		{
			this->!MonitorForm();
			if (m_displayBmp != nullptr)
			{
				if (this->picView != nullptr && this->picView->Image == m_displayBmp)
				{
					this->picView->Image = nullptr;
				}
				delete m_displayBmp;
				m_displayBmp = nullptr;
			}
			if (components)
			{
				delete components;
			}
		}

		!MonitorForm()
		{
			ReleaseNative();
		}

		virtual void WndProc(System::Windows::Forms::Message% m) override;

	private:
		MonitorNative* m_native;
		SourceKind m_source;
		bool m_running;
		bool m_opening;              // async webcam open in progress
		bool m_suppressCameraEvent;  // ignore SelectedIndexChanged while refilling the picker
		bool m_lastAlertIsZoneEntry; // header text: "entered zone" vs "wrong uniform"
		bool m_drawingZone;
		bool m_reconnecting;
		int m_reconnectAttempt;
		System::String^ m_cameraSourceLabel;
		double m_fps;
		double m_detFps;
		double m_videoFps;
		unsigned long long m_lastFrameSeq;
		unsigned long long m_lastDetSeq;
		unsigned long long m_renderedFrames;
		System::Int64 m_alertFlashUntil;
		System::Int64 m_lastEventCount;
		System::Int64 m_lastStatusUpdateMs;
		int m_lastTotalCount;
		int m_lastInZoneCount;
		int m_lastOkCount;
		int m_lastBadCount;
		System::Diagnostics::Stopwatch^ m_clock;
		System::Drawing::Bitmap^ m_displayBmp;

		void EnsureNative();
		void ReleaseNative();
		void ReleaseCapture();
		void LoadModel();
		void LoadSavedReference();
		void ShowPlaceholder(System::String^ text);
		void SetSource(SourceKind kind, System::String^ info);
		void OnAsyncFrameReady();
		bool ReadNextFrame();
		void ProcessFrame();
		void RenderView();
		void UpdateStatus();
		void UpdateButtons();
		void FinishZone();
		void StopRunning(System::String^ reason);
		void RefreshCameras();
		void BeginOpenSelectedCamera();
		void LoadZoneFromDisk();
		void SaveZoneToDisk();
		void ApplyPendingZone();
		void ToggleFlip(bool horizontal);
		void UpdateFlipButtons();
		void LoadFlipFromDisk();

	private: System::Windows::Forms::Panel^ pnlHeader;
	private: System::Windows::Forms::Label^ lblLogo;
	private: System::Windows::Forms::Label^ lblBrand;
	private: System::Windows::Forms::Label^ lblPageTitle;
	private: System::Windows::Forms::Panel^ pnlHeaderRule;
	private: System::Windows::Forms::Panel^ pnlChip;
	private: System::Windows::Forms::Label^ lblStatusChip;
	private: System::Windows::Forms::Button^ btnOpenSetup;
	private: System::Windows::Forms::Button^ btnOpenLog;
	private: System::Windows::Forms::Panel^ pnlSidebar;
	private: System::Windows::Forms::Panel^ cardSource;
	private: System::Windows::Forms::Label^ cardSourceEyebrow;
	private: System::Windows::Forms::Label^ cardSourceTitle;
	private: System::Windows::Forms::ComboBox^ cmbCamera;
	private: System::Windows::Forms::Button^ btnRefreshCam;
	private: System::Windows::Forms::Button^ btnFlipH;
	private: System::Windows::Forms::Button^ btnFlipV;
	private: System::Windows::Forms::Label^ lblSourceInfo;
	private: System::Windows::Forms::Panel^ cardZone;
	private: System::Windows::Forms::Label^ cardZoneEyebrow;
	private: System::Windows::Forms::Label^ cardZoneTitle;
	private: System::Windows::Forms::Button^ btnDrawZone;
	private: System::Windows::Forms::Button^ btnClearZone;
	private: System::Windows::Forms::Label^ lblZoneInfo;
	private: System::Windows::Forms::Panel^ cardControl;
	private: System::Windows::Forms::Label^ cardControlEyebrow;
	private: System::Windows::Forms::Label^ cardControlTitle;
	private: System::Windows::Forms::Button^ btnStart;
	private: System::Windows::Forms::Button^ btnStop;
	private: System::Windows::Forms::Panel^ cardStatus;
	private: System::Windows::Forms::Label^ cardStatusEyebrow;
	private: System::Windows::Forms::Label^ cardStatusTitle;
	private: System::Windows::Forms::Panel^ tileTotal;
	private: System::Windows::Forms::Panel^ barTotal;
	private: System::Windows::Forms::Label^ lblTotalValue;
	private: System::Windows::Forms::Label^ lblTotalCaption;
	private: System::Windows::Forms::Panel^ tileInZone;
	private: System::Windows::Forms::Panel^ barInZone;
	private: System::Windows::Forms::Label^ lblInZoneValue;
	private: System::Windows::Forms::Label^ lblInZoneCaption;
	private: System::Windows::Forms::Panel^ tileOk;
	private: System::Windows::Forms::Panel^ barOk;
	private: System::Windows::Forms::Label^ lblOkValue;
	private: System::Windows::Forms::Label^ lblOkCaption;
	private: System::Windows::Forms::Panel^ tileBad;
	private: System::Windows::Forms::Panel^ barBad;
	private: System::Windows::Forms::Label^ lblBadValue;
	private: System::Windows::Forms::Label^ lblBadCaption;
	private: System::Windows::Forms::Label^ lblBreakdown;
	private: System::Windows::Forms::Label^ lblFps;
	private: System::Windows::Forms::Label^ lblModel;
	private: System::Windows::Forms::Label^ lblRef;
	private: System::Windows::Forms::Panel^ pnlStage;
	private: System::Windows::Forms::Panel^ pnlStageCard;
	private: System::Windows::Forms::PictureBox^ picView;
	private: System::Windows::Forms::Label^ lblHint;
	private: System::Windows::Forms::Timer^ tmrFrame;
	private: System::Windows::Forms::Timer^ tmrCameraOpen;
	private: System::ComponentModel::IContainer^ components;

#pragma region Windows Form Designer generated code
		void InitializeComponent(void)
		{
			this->components = (gcnew System::ComponentModel::Container());
			this->pnlHeader = (gcnew System::Windows::Forms::Panel());
			this->lblLogo = (gcnew System::Windows::Forms::Label());
			this->lblBrand = (gcnew System::Windows::Forms::Label());
			this->lblPageTitle = (gcnew System::Windows::Forms::Label());
			this->pnlHeaderRule = (gcnew System::Windows::Forms::Panel());
			this->pnlChip = (gcnew System::Windows::Forms::Panel());
			this->lblStatusChip = (gcnew System::Windows::Forms::Label());
			this->btnOpenSetup = (gcnew System::Windows::Forms::Button());
			this->btnOpenLog = (gcnew System::Windows::Forms::Button());
			this->pnlSidebar = (gcnew System::Windows::Forms::Panel());
			this->cardSource = (gcnew System::Windows::Forms::Panel());
			this->cardSourceEyebrow = (gcnew System::Windows::Forms::Label());
			this->cardSourceTitle = (gcnew System::Windows::Forms::Label());
			this->cmbCamera = (gcnew System::Windows::Forms::ComboBox());
			this->btnRefreshCam = (gcnew System::Windows::Forms::Button());
			this->btnFlipH = (gcnew System::Windows::Forms::Button());
			this->btnFlipV = (gcnew System::Windows::Forms::Button());
			this->lblSourceInfo = (gcnew System::Windows::Forms::Label());
			this->cardZone = (gcnew System::Windows::Forms::Panel());
			this->cardZoneEyebrow = (gcnew System::Windows::Forms::Label());
			this->cardZoneTitle = (gcnew System::Windows::Forms::Label());
			this->btnDrawZone = (gcnew System::Windows::Forms::Button());
			this->btnClearZone = (gcnew System::Windows::Forms::Button());
			this->lblZoneInfo = (gcnew System::Windows::Forms::Label());
			this->cardControl = (gcnew System::Windows::Forms::Panel());
			this->cardControlEyebrow = (gcnew System::Windows::Forms::Label());
			this->cardControlTitle = (gcnew System::Windows::Forms::Label());
			this->btnStart = (gcnew System::Windows::Forms::Button());
			this->btnStop = (gcnew System::Windows::Forms::Button());
			this->cardStatus = (gcnew System::Windows::Forms::Panel());
			this->cardStatusEyebrow = (gcnew System::Windows::Forms::Label());
			this->cardStatusTitle = (gcnew System::Windows::Forms::Label());
			this->tileTotal = (gcnew System::Windows::Forms::Panel());
			this->barTotal = (gcnew System::Windows::Forms::Panel());
			this->lblTotalValue = (gcnew System::Windows::Forms::Label());
			this->lblTotalCaption = (gcnew System::Windows::Forms::Label());
			this->tileInZone = (gcnew System::Windows::Forms::Panel());
			this->barInZone = (gcnew System::Windows::Forms::Panel());
			this->lblInZoneValue = (gcnew System::Windows::Forms::Label());
			this->lblInZoneCaption = (gcnew System::Windows::Forms::Label());
			this->tileOk = (gcnew System::Windows::Forms::Panel());
			this->barOk = (gcnew System::Windows::Forms::Panel());
			this->lblOkValue = (gcnew System::Windows::Forms::Label());
			this->lblOkCaption = (gcnew System::Windows::Forms::Label());
			this->tileBad = (gcnew System::Windows::Forms::Panel());
			this->barBad = (gcnew System::Windows::Forms::Panel());
			this->lblBadValue = (gcnew System::Windows::Forms::Label());
			this->lblBadCaption = (gcnew System::Windows::Forms::Label());
			this->lblBreakdown = (gcnew System::Windows::Forms::Label());
			this->lblFps = (gcnew System::Windows::Forms::Label());
			this->lblModel = (gcnew System::Windows::Forms::Label());
			this->lblRef = (gcnew System::Windows::Forms::Label());
			this->pnlStage = (gcnew System::Windows::Forms::Panel());
			this->pnlStageCard = (gcnew System::Windows::Forms::Panel());
			this->picView = (gcnew System::Windows::Forms::PictureBox());
			this->lblHint = (gcnew System::Windows::Forms::Label());
			this->tmrFrame = (gcnew System::Windows::Forms::Timer(this->components));
			this->tmrCameraOpen = (gcnew System::Windows::Forms::Timer(this->components));
			this->pnlHeader->SuspendLayout();
			this->pnlChip->SuspendLayout();
			this->pnlSidebar->SuspendLayout();
			this->cardSource->SuspendLayout();
			this->cardZone->SuspendLayout();
			this->cardControl->SuspendLayout();
			this->cardStatus->SuspendLayout();
			this->tileTotal->SuspendLayout();
			this->tileInZone->SuspendLayout();
			this->tileOk->SuspendLayout();
			this->tileBad->SuspendLayout();
			this->pnlStage->SuspendLayout();
			this->pnlStageCard->SuspendLayout();
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->picView))->BeginInit();
			this->SuspendLayout();
			// 
			// pnlHeader
			// 
			this->pnlHeader->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->pnlHeader->Location = System::Drawing::Point(0, 0);
			this->pnlHeader->Name = L"pnlHeader";
			this->pnlHeader->Size = System::Drawing::Size(1280, 64);
			this->pnlHeader->TabIndex = 0;
			this->pnlHeader->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->pnlHeader->Dock = System::Windows::Forms::DockStyle::Top;
			// 
			// lblLogo
			// 
			this->lblLogo->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblLogo->Location = System::Drawing::Point(22, 14);
			this->lblLogo->Name = L"lblLogo";
			this->lblLogo->Size = System::Drawing::Size(36, 36);
			this->lblLogo->TabIndex = 1;
			this->lblLogo->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->lblLogo->Font = (gcnew System::Drawing::Font(L"Segoe UI", 11.0F, System::Drawing::FontStyle::Bold));
			this->lblLogo->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->lblLogo->Text = L"UA";
			this->lblLogo->TextAlign = System::Drawing::ContentAlignment::MiddleCenter;
			// 
			// lblBrand
			// 
			this->lblBrand->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblBrand->Location = System::Drawing::Point(70, 13);
			this->lblBrand->Name = L"lblBrand";
			this->lblBrand->Size = System::Drawing::Size(420, 16);
			this->lblBrand->TabIndex = 2;
			this->lblBrand->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->lblBrand->Font = (gcnew System::Drawing::Font(L"Segoe UI", 7.5F, System::Drawing::FontStyle::Bold));
			this->lblBrand->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(202)), static_cast<System::Int32>(static_cast<System::Byte>(138)), static_cast<System::Int32>(static_cast<System::Byte>(4)));
			this->lblBrand->Text = L"UNIFORM ACCESS GUARD";
			this->lblBrand->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// lblPageTitle
			// 
			this->lblPageTitle->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblPageTitle->Location = System::Drawing::Point(69, 29);
			this->lblPageTitle->Name = L"lblPageTitle";
			this->lblPageTitle->Size = System::Drawing::Size(520, 24);
			this->lblPageTitle->TabIndex = 3;
			this->lblPageTitle->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->lblPageTitle->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 13.0F, System::Drawing::FontStyle::Regular));
			this->lblPageTitle->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->lblPageTitle->Text = L"ศูนย์เฝ้าระวัง  ·  Monitor";
			this->lblPageTitle->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// pnlHeaderRule
			// 
			this->pnlHeaderRule->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->pnlHeaderRule->Location = System::Drawing::Point(0, 64);
			this->pnlHeaderRule->Name = L"pnlHeaderRule";
			this->pnlHeaderRule->Size = System::Drawing::Size(1280, 2);
			this->pnlHeaderRule->TabIndex = 4;
			this->pnlHeaderRule->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->pnlHeaderRule->Dock = System::Windows::Forms::DockStyle::Top;
			// 
			// pnlChip
			// 
			this->pnlChip->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Right);
			this->pnlChip->Location = System::Drawing::Point(632, 14);
			this->pnlChip->Name = L"pnlChip";
			this->pnlChip->Size = System::Drawing::Size(340, 36);
			this->pnlChip->TabIndex = 5;
			this->pnlChip->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->pnlChip->Tag = L"pill";
			this->pnlChip->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(41)), static_cast<System::Int32>(static_cast<System::Byte>(37)), static_cast<System::Int32>(static_cast<System::Byte>(36)));
			// 
			// lblStatusChip
			// 
			this->lblStatusChip->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblStatusChip->Location = System::Drawing::Point(16, 4);
			this->lblStatusChip->Name = L"lblStatusChip";
			this->lblStatusChip->Size = System::Drawing::Size(308, 28);
			this->lblStatusChip->TabIndex = 6;
			this->lblStatusChip->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(41)), static_cast<System::Int32>(static_cast<System::Byte>(37)), static_cast<System::Int32>(static_cast<System::Byte>(36)));
			this->lblStatusChip->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.0F, System::Drawing::FontStyle::Regular));
			this->lblStatusChip->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(231)), static_cast<System::Int32>(static_cast<System::Byte>(229)), static_cast<System::Int32>(static_cast<System::Byte>(228)));
			this->lblStatusChip->Text = L"●  เลือกแหล่งภาพเพื่อเริ่มต้น";
			this->lblStatusChip->TextAlign = System::Drawing::ContentAlignment::MiddleCenter;
			// 
			// btnOpenSetup
			// 
			this->btnOpenSetup->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Right);
			this->btnOpenSetup->Location = System::Drawing::Point(986, 14);
			this->btnOpenSetup->Name = L"btnOpenSetup";
			this->btnOpenSetup->Size = System::Drawing::Size(132, 36);
			this->btnOpenSetup->TabIndex = 7;
			this->btnOpenSetup->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(41)), static_cast<System::Int32>(static_cast<System::Byte>(37)), static_cast<System::Int32>(static_cast<System::Byte>(36)));
			this->btnOpenSetup->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnOpenSetup->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			this->btnOpenSetup->FlatAppearance->BorderSize = 1;
			this->btnOpenSetup->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->btnOpenSetup->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->btnOpenSetup->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnOpenSetup->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.0F, System::Drawing::FontStyle::Regular));
			this->btnOpenSetup->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnOpenSetup->Text = L"ตั้งค่าเสื้อ";
			this->btnOpenSetup->UseVisualStyleBackColor = false;
			this->btnOpenSetup->Click += gcnew System::EventHandler(this, &MonitorForm::btnOpenSetup_Click);
			// 
			// btnOpenLog
			// 
			this->btnOpenLog->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Right);
			this->btnOpenLog->Location = System::Drawing::Point(1126, 14);
			this->btnOpenLog->Name = L"btnOpenLog";
			this->btnOpenLog->Size = System::Drawing::Size(134, 36);
			this->btnOpenLog->TabIndex = 8;
			this->btnOpenLog->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(41)), static_cast<System::Int32>(static_cast<System::Byte>(37)), static_cast<System::Int32>(static_cast<System::Byte>(36)));
			this->btnOpenLog->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnOpenLog->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			this->btnOpenLog->FlatAppearance->BorderSize = 1;
			this->btnOpenLog->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->btnOpenLog->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->btnOpenLog->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnOpenLog->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.0F, System::Drawing::FontStyle::Regular));
			this->btnOpenLog->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnOpenLog->Text = L"บันทึกแจ้งเตือน";
			this->btnOpenLog->UseVisualStyleBackColor = false;
			this->btnOpenLog->Click += gcnew System::EventHandler(this, &MonitorForm::btnOpenLog_Click);
			// 
			// pnlSidebar
			// 
			this->pnlSidebar->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->pnlSidebar->Location = System::Drawing::Point(940, 66);
			this->pnlSidebar->Name = L"pnlSidebar";
			this->pnlSidebar->Size = System::Drawing::Size(340, 774);
			this->pnlSidebar->TabIndex = 9;
			this->pnlSidebar->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->pnlSidebar->Dock = System::Windows::Forms::DockStyle::Right;
			this->pnlSidebar->AutoScroll = true;
			// 
			// cardSource
			// 
			this->cardSource->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->cardSource->Location = System::Drawing::Point(20, 20);
			this->cardSource->Name = L"cardSource";
			this->cardSource->Size = System::Drawing::Size(300, 170);
			this->cardSource->TabIndex = 10;
			this->cardSource->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->cardSource->Tag = L"card";
			// 
			// cardSourceEyebrow
			// 
			this->cardSourceEyebrow->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->cardSourceEyebrow->Location = System::Drawing::Point(18, 14);
			this->cardSourceEyebrow->Name = L"cardSourceEyebrow";
			this->cardSourceEyebrow->Size = System::Drawing::Size(264, 16);
			this->cardSourceEyebrow->TabIndex = 11;
			this->cardSourceEyebrow->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->cardSourceEyebrow->Font = (gcnew System::Drawing::Font(L"Segoe UI", 7.5F, System::Drawing::FontStyle::Bold));
			this->cardSourceEyebrow->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->cardSourceEyebrow->Text = L"01  ·  CAMERA";
			this->cardSourceEyebrow->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// cardSourceTitle
			// 
			this->cardSourceTitle->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->cardSourceTitle->Location = System::Drawing::Point(18, 30);
			this->cardSourceTitle->Name = L"cardSourceTitle";
			this->cardSourceTitle->Size = System::Drawing::Size(264, 24);
			this->cardSourceTitle->TabIndex = 12;
			this->cardSourceTitle->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->cardSourceTitle->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 11.0F, System::Drawing::FontStyle::Regular));
			this->cardSourceTitle->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->cardSourceTitle->Text = L"กล้อง (Webcam)";
			this->cardSourceTitle->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// cmbCamera
			// 
			this->cmbCamera->Location = System::Drawing::Point(18, 62);
			this->cmbCamera->Name = L"cmbCamera";
			this->cmbCamera->Size = System::Drawing::Size(190, 36);
			this->cmbCamera->TabIndex = 13;
			this->cmbCamera->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->cmbCamera->Cursor = System::Windows::Forms::Cursors::Hand;
			this->cmbCamera->DrawMode = System::Windows::Forms::DrawMode::OwnerDrawFixed;
			this->cmbCamera->DropDownStyle = System::Windows::Forms::ComboBoxStyle::DropDownList;
			this->cmbCamera->DropDownWidth = 320;
			this->cmbCamera->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->cmbCamera->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.5F, System::Drawing::FontStyle::Regular));
			this->cmbCamera->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->cmbCamera->ItemHeight = 30;
			this->cmbCamera->DrawItem += gcnew System::Windows::Forms::DrawItemEventHandler(this, &MonitorForm::cmbCamera_DrawItem);
			this->cmbCamera->SelectedIndexChanged += gcnew System::EventHandler(this, &MonitorForm::cmbCamera_SelectedIndexChanged);
			// 
			// btnRefreshCam
			// 
			this->btnRefreshCam->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->btnRefreshCam->Location = System::Drawing::Point(216, 62);
			this->btnRefreshCam->Name = L"btnRefreshCam";
			this->btnRefreshCam->Size = System::Drawing::Size(66, 36);
			this->btnRefreshCam->TabIndex = 14;
			this->btnRefreshCam->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->btnRefreshCam->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnRefreshCam->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(214)), static_cast<System::Int32>(static_cast<System::Byte>(211)), static_cast<System::Int32>(static_cast<System::Byte>(209)));
			this->btnRefreshCam->FlatAppearance->BorderSize = 1;
			this->btnRefreshCam->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnRefreshCam->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnRefreshCam->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnRefreshCam->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.0F, System::Drawing::FontStyle::Regular));
			this->btnRefreshCam->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->btnRefreshCam->Text = L"รีเฟรช";
			this->btnRefreshCam->UseVisualStyleBackColor = false;
			this->btnRefreshCam->Click += gcnew System::EventHandler(this, &MonitorForm::btnRefreshCam_Click);
			// 
			// btnFlipH
			// 
			this->btnFlipH->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->btnFlipH->Location = System::Drawing::Point(18, 106);
			this->btnFlipH->Name = L"btnFlipH";
			this->btnFlipH->Size = System::Drawing::Size(128, 32);
			this->btnFlipH->TabIndex = 15;
			this->btnFlipH->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->btnFlipH->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnFlipH->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(214)), static_cast<System::Int32>(static_cast<System::Byte>(211)), static_cast<System::Int32>(static_cast<System::Byte>(209)));
			this->btnFlipH->FlatAppearance->BorderSize = 1;
			this->btnFlipH->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnFlipH->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnFlipH->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnFlipH->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.0F, System::Drawing::FontStyle::Regular));
			this->btnFlipH->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->btnFlipH->Text = L"↔  กลับซ้าย-ขวา";
			this->btnFlipH->UseVisualStyleBackColor = false;
			this->btnFlipH->Click += gcnew System::EventHandler(this, &MonitorForm::btnFlipH_Click);
			// 
			// btnFlipV
			// 
			this->btnFlipV->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->btnFlipV->Location = System::Drawing::Point(154, 106);
			this->btnFlipV->Name = L"btnFlipV";
			this->btnFlipV->Size = System::Drawing::Size(128, 32);
			this->btnFlipV->TabIndex = 16;
			this->btnFlipV->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->btnFlipV->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnFlipV->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(214)), static_cast<System::Int32>(static_cast<System::Byte>(211)), static_cast<System::Int32>(static_cast<System::Byte>(209)));
			this->btnFlipV->FlatAppearance->BorderSize = 1;
			this->btnFlipV->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnFlipV->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnFlipV->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnFlipV->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.0F, System::Drawing::FontStyle::Regular));
			this->btnFlipV->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->btnFlipV->Text = L"↕  กลับบน-ล่าง";
			this->btnFlipV->UseVisualStyleBackColor = false;
			this->btnFlipV->Click += gcnew System::EventHandler(this, &MonitorForm::btnFlipV_Click);
			// 
			// lblSourceInfo
			// 
			this->lblSourceInfo->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblSourceInfo->Location = System::Drawing::Point(18, 144);
			this->lblSourceInfo->Name = L"lblSourceInfo";
			this->lblSourceInfo->Size = System::Drawing::Size(264, 18);
			this->lblSourceInfo->TabIndex = 17;
			this->lblSourceInfo->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->lblSourceInfo->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.5F, System::Drawing::FontStyle::Regular));
			this->lblSourceInfo->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			this->lblSourceInfo->Text = L"ยังไม่ได้เปิดกล้อง";
			this->lblSourceInfo->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// cardZone
			// 
			this->cardZone->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->cardZone->Location = System::Drawing::Point(20, 202);
			this->cardZone->Name = L"cardZone";
			this->cardZone->Size = System::Drawing::Size(300, 132);
			this->cardZone->TabIndex = 18;
			this->cardZone->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->cardZone->Tag = L"card";
			// 
			// cardZoneEyebrow
			// 
			this->cardZoneEyebrow->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->cardZoneEyebrow->Location = System::Drawing::Point(18, 14);
			this->cardZoneEyebrow->Name = L"cardZoneEyebrow";
			this->cardZoneEyebrow->Size = System::Drawing::Size(264, 16);
			this->cardZoneEyebrow->TabIndex = 19;
			this->cardZoneEyebrow->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->cardZoneEyebrow->Font = (gcnew System::Drawing::Font(L"Segoe UI", 7.5F, System::Drawing::FontStyle::Bold));
			this->cardZoneEyebrow->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->cardZoneEyebrow->Text = L"02  ·  RESTRICTED ZONE";
			this->cardZoneEyebrow->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// cardZoneTitle
			// 
			this->cardZoneTitle->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->cardZoneTitle->Location = System::Drawing::Point(18, 30);
			this->cardZoneTitle->Name = L"cardZoneTitle";
			this->cardZoneTitle->Size = System::Drawing::Size(264, 24);
			this->cardZoneTitle->TabIndex = 20;
			this->cardZoneTitle->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->cardZoneTitle->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 11.0F, System::Drawing::FontStyle::Regular));
			this->cardZoneTitle->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->cardZoneTitle->Text = L"โซนหวงห้าม";
			this->cardZoneTitle->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// btnDrawZone
			// 
			this->btnDrawZone->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->btnDrawZone->Location = System::Drawing::Point(18, 64);
			this->btnDrawZone->Name = L"btnDrawZone";
			this->btnDrawZone->Size = System::Drawing::Size(128, 40);
			this->btnDrawZone->TabIndex = 21;
			this->btnDrawZone->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->btnDrawZone->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnDrawZone->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->btnDrawZone->FlatAppearance->BorderSize = 1;
			this->btnDrawZone->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(133)), static_cast<System::Int32>(static_cast<System::Byte>(77)), static_cast<System::Int32>(static_cast<System::Byte>(14)));
			this->btnDrawZone->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(133)), static_cast<System::Int32>(static_cast<System::Byte>(77)), static_cast<System::Int32>(static_cast<System::Byte>(14)));
			this->btnDrawZone->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnDrawZone->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.5F, System::Drawing::FontStyle::Regular));
			this->btnDrawZone->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->btnDrawZone->Text = L"วาดโซน";
			this->btnDrawZone->UseVisualStyleBackColor = false;
			this->btnDrawZone->Click += gcnew System::EventHandler(this, &MonitorForm::btnDrawZone_Click);
			// 
			// btnClearZone
			// 
			this->btnClearZone->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->btnClearZone->Location = System::Drawing::Point(154, 64);
			this->btnClearZone->Name = L"btnClearZone";
			this->btnClearZone->Size = System::Drawing::Size(128, 40);
			this->btnClearZone->TabIndex = 22;
			this->btnClearZone->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->btnClearZone->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnClearZone->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(214)), static_cast<System::Int32>(static_cast<System::Byte>(211)), static_cast<System::Int32>(static_cast<System::Byte>(209)));
			this->btnClearZone->FlatAppearance->BorderSize = 1;
			this->btnClearZone->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnClearZone->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnClearZone->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnClearZone->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.5F, System::Drawing::FontStyle::Regular));
			this->btnClearZone->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->btnClearZone->Text = L"ล้างโซน";
			this->btnClearZone->UseVisualStyleBackColor = false;
			this->btnClearZone->Click += gcnew System::EventHandler(this, &MonitorForm::btnClearZone_Click);
			// 
			// lblZoneInfo
			// 
			this->lblZoneInfo->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblZoneInfo->Location = System::Drawing::Point(18, 108);
			this->lblZoneInfo->Name = L"lblZoneInfo";
			this->lblZoneInfo->Size = System::Drawing::Size(264, 18);
			this->lblZoneInfo->TabIndex = 23;
			this->lblZoneInfo->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->lblZoneInfo->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.5F, System::Drawing::FontStyle::Regular));
			this->lblZoneInfo->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			this->lblZoneInfo->Text = L"ยังไม่มีโซน";
			this->lblZoneInfo->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// cardControl
			// 
			this->cardControl->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->cardControl->Location = System::Drawing::Point(20, 346);
			this->cardControl->Name = L"cardControl";
			this->cardControl->Size = System::Drawing::Size(300, 116);
			this->cardControl->TabIndex = 24;
			this->cardControl->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->cardControl->Tag = L"card";
			// 
			// cardControlEyebrow
			// 
			this->cardControlEyebrow->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->cardControlEyebrow->Location = System::Drawing::Point(18, 14);
			this->cardControlEyebrow->Name = L"cardControlEyebrow";
			this->cardControlEyebrow->Size = System::Drawing::Size(264, 16);
			this->cardControlEyebrow->TabIndex = 25;
			this->cardControlEyebrow->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->cardControlEyebrow->Font = (gcnew System::Drawing::Font(L"Segoe UI", 7.5F, System::Drawing::FontStyle::Bold));
			this->cardControlEyebrow->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->cardControlEyebrow->Text = L"03  ·  CONTROL";
			this->cardControlEyebrow->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// cardControlTitle
			// 
			this->cardControlTitle->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->cardControlTitle->Location = System::Drawing::Point(18, 30);
			this->cardControlTitle->Name = L"cardControlTitle";
			this->cardControlTitle->Size = System::Drawing::Size(264, 24);
			this->cardControlTitle->TabIndex = 26;
			this->cardControlTitle->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->cardControlTitle->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 11.0F, System::Drawing::FontStyle::Regular));
			this->cardControlTitle->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->cardControlTitle->Text = L"การตรวจ";
			this->cardControlTitle->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// btnStart
			// 
			this->btnStart->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->btnStart->Location = System::Drawing::Point(18, 62);
			this->btnStart->Name = L"btnStart";
			this->btnStart->Size = System::Drawing::Size(128, 40);
			this->btnStart->TabIndex = 27;
			this->btnStart->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->btnStart->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnStart->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->btnStart->FlatAppearance->BorderSize = 1;
			this->btnStart->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->btnStart->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->btnStart->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnStart->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 10.0F, System::Drawing::FontStyle::Regular));
			this->btnStart->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->btnStart->Text = L"▶  เริ่มตรวจ";
			this->btnStart->UseVisualStyleBackColor = false;
			this->btnStart->Click += gcnew System::EventHandler(this, &MonitorForm::btnStart_Click);
			// 
			// btnStop
			// 
			this->btnStop->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->btnStop->Location = System::Drawing::Point(154, 62);
			this->btnStop->Name = L"btnStop";
			this->btnStop->Size = System::Drawing::Size(128, 40);
			this->btnStop->TabIndex = 28;
			this->btnStop->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->btnStop->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnStop->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(252)), static_cast<System::Int32>(static_cast<System::Byte>(165)), static_cast<System::Int32>(static_cast<System::Byte>(165)));
			this->btnStop->FlatAppearance->BorderSize = 1;
			this->btnStop->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(254)), static_cast<System::Int32>(static_cast<System::Byte>(242)), static_cast<System::Int32>(static_cast<System::Byte>(242)));
			this->btnStop->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(254)), static_cast<System::Int32>(static_cast<System::Byte>(242)), static_cast<System::Int32>(static_cast<System::Byte>(242)));
			this->btnStop->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnStop->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 10.0F, System::Drawing::FontStyle::Regular));
			this->btnStop->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(185)), static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(28)));
			this->btnStop->Text = L"■  หยุด";
			this->btnStop->UseVisualStyleBackColor = false;
			this->btnStop->Click += gcnew System::EventHandler(this, &MonitorForm::btnStop_Click);
			// 
			// cardStatus
			// 
			this->cardStatus->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->cardStatus->Location = System::Drawing::Point(20, 474);
			this->cardStatus->Name = L"cardStatus";
			this->cardStatus->Size = System::Drawing::Size(300, 292);
			this->cardStatus->TabIndex = 29;
			this->cardStatus->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->cardStatus->Tag = L"card";
			// 
			// cardStatusEyebrow
			// 
			this->cardStatusEyebrow->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->cardStatusEyebrow->Location = System::Drawing::Point(18, 14);
			this->cardStatusEyebrow->Name = L"cardStatusEyebrow";
			this->cardStatusEyebrow->Size = System::Drawing::Size(264, 16);
			this->cardStatusEyebrow->TabIndex = 30;
			this->cardStatusEyebrow->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->cardStatusEyebrow->Font = (gcnew System::Drawing::Font(L"Segoe UI", 7.5F, System::Drawing::FontStyle::Bold));
			this->cardStatusEyebrow->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->cardStatusEyebrow->Text = L"04  ·  LIVE STATUS";
			this->cardStatusEyebrow->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// cardStatusTitle
			// 
			this->cardStatusTitle->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->cardStatusTitle->Location = System::Drawing::Point(18, 30);
			this->cardStatusTitle->Name = L"cardStatusTitle";
			this->cardStatusTitle->Size = System::Drawing::Size(264, 24);
			this->cardStatusTitle->TabIndex = 31;
			this->cardStatusTitle->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->cardStatusTitle->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 11.0F, System::Drawing::FontStyle::Regular));
			this->cardStatusTitle->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->cardStatusTitle->Text = L"สถานะ";
			this->cardStatusTitle->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// tileTotal
			// 
			this->tileTotal->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->tileTotal->Location = System::Drawing::Point(18, 62);
			this->tileTotal->Name = L"tileTotal";
			this->tileTotal->Size = System::Drawing::Size(128, 62);
			this->tileTotal->TabIndex = 32;
			this->tileTotal->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->tileTotal->Tag = L"soft";
			this->tileTotal->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			// 
			// barTotal
			// 
			this->barTotal->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->barTotal->Location = System::Drawing::Point(12, 14);
			this->barTotal->Name = L"barTotal";
			this->barTotal->Size = System::Drawing::Size(3, 34);
			this->barTotal->TabIndex = 33;
			this->barTotal->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			// 
			// lblTotalValue
			// 
			this->lblTotalValue->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblTotalValue->Location = System::Drawing::Point(22, 2);
			this->lblTotalValue->Name = L"lblTotalValue";
			this->lblTotalValue->Size = System::Drawing::Size(100, 36);
			this->lblTotalValue->TabIndex = 34;
			this->lblTotalValue->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->lblTotalValue->Font = (gcnew System::Drawing::Font(L"Segoe UI Light", 20.0F, System::Drawing::FontStyle::Regular));
			this->lblTotalValue->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->lblTotalValue->Text = L"0";
			this->lblTotalValue->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// lblTotalCaption
			// 
			this->lblTotalCaption->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblTotalCaption->Location = System::Drawing::Point(24, 36);
			this->lblTotalCaption->Name = L"lblTotalCaption";
			this->lblTotalCaption->Size = System::Drawing::Size(98, 20);
			this->lblTotalCaption->TabIndex = 35;
			this->lblTotalCaption->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->lblTotalCaption->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.5F, System::Drawing::FontStyle::Regular));
			this->lblTotalCaption->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			this->lblTotalCaption->Text = L"คนทั้งหมด";
			this->lblTotalCaption->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// tileInZone
			// 
			this->tileInZone->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->tileInZone->Location = System::Drawing::Point(154, 62);
			this->tileInZone->Name = L"tileInZone";
			this->tileInZone->Size = System::Drawing::Size(128, 62);
			this->tileInZone->TabIndex = 36;
			this->tileInZone->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->tileInZone->Tag = L"soft";
			this->tileInZone->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			// 
			// barInZone
			// 
			this->barInZone->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->barInZone->Location = System::Drawing::Point(12, 14);
			this->barInZone->Name = L"barInZone";
			this->barInZone->Size = System::Drawing::Size(3, 34);
			this->barInZone->TabIndex = 37;
			this->barInZone->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			// 
			// lblInZoneValue
			// 
			this->lblInZoneValue->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblInZoneValue->Location = System::Drawing::Point(22, 2);
			this->lblInZoneValue->Name = L"lblInZoneValue";
			this->lblInZoneValue->Size = System::Drawing::Size(100, 36);
			this->lblInZoneValue->TabIndex = 38;
			this->lblInZoneValue->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->lblInZoneValue->Font = (gcnew System::Drawing::Font(L"Segoe UI Light", 20.0F, System::Drawing::FontStyle::Regular));
			this->lblInZoneValue->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->lblInZoneValue->Text = L"0";
			this->lblInZoneValue->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// lblInZoneCaption
			// 
			this->lblInZoneCaption->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblInZoneCaption->Location = System::Drawing::Point(24, 36);
			this->lblInZoneCaption->Name = L"lblInZoneCaption";
			this->lblInZoneCaption->Size = System::Drawing::Size(98, 20);
			this->lblInZoneCaption->TabIndex = 39;
			this->lblInZoneCaption->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->lblInZoneCaption->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.5F, System::Drawing::FontStyle::Regular));
			this->lblInZoneCaption->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			this->lblInZoneCaption->Text = L"คนในโซน";
			this->lblInZoneCaption->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// tileOk
			// 
			this->tileOk->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->tileOk->Location = System::Drawing::Point(18, 132);
			this->tileOk->Name = L"tileOk";
			this->tileOk->Size = System::Drawing::Size(128, 62);
			this->tileOk->TabIndex = 40;
			this->tileOk->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->tileOk->Tag = L"soft";
			this->tileOk->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			// 
			// barOk
			// 
			this->barOk->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->barOk->Location = System::Drawing::Point(12, 14);
			this->barOk->Name = L"barOk";
			this->barOk->Size = System::Drawing::Size(3, 34);
			this->barOk->TabIndex = 41;
			this->barOk->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(21)), static_cast<System::Int32>(static_cast<System::Byte>(128)), static_cast<System::Int32>(static_cast<System::Byte>(61)));
			// 
			// lblOkValue
			// 
			this->lblOkValue->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblOkValue->Location = System::Drawing::Point(22, 2);
			this->lblOkValue->Name = L"lblOkValue";
			this->lblOkValue->Size = System::Drawing::Size(100, 36);
			this->lblOkValue->TabIndex = 42;
			this->lblOkValue->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->lblOkValue->Font = (gcnew System::Drawing::Font(L"Segoe UI Light", 20.0F, System::Drawing::FontStyle::Regular));
			this->lblOkValue->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(21)), static_cast<System::Int32>(static_cast<System::Byte>(128)), static_cast<System::Int32>(static_cast<System::Byte>(61)));
			this->lblOkValue->Text = L"0";
			this->lblOkValue->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// lblOkCaption
			// 
			this->lblOkCaption->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblOkCaption->Location = System::Drawing::Point(24, 36);
			this->lblOkCaption->Name = L"lblOkCaption";
			this->lblOkCaption->Size = System::Drawing::Size(98, 20);
			this->lblOkCaption->TabIndex = 43;
			this->lblOkCaption->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->lblOkCaption->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.5F, System::Drawing::FontStyle::Regular));
			this->lblOkCaption->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			this->lblOkCaption->Text = L"ใส่ถูก";
			this->lblOkCaption->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// tileBad
			// 
			this->tileBad->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->tileBad->Location = System::Drawing::Point(154, 132);
			this->tileBad->Name = L"tileBad";
			this->tileBad->Size = System::Drawing::Size(128, 62);
			this->tileBad->TabIndex = 44;
			this->tileBad->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->tileBad->Tag = L"soft";
			this->tileBad->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			// 
			// barBad
			// 
			this->barBad->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->barBad->Location = System::Drawing::Point(12, 14);
			this->barBad->Name = L"barBad";
			this->barBad->Size = System::Drawing::Size(3, 34);
			this->barBad->TabIndex = 45;
			this->barBad->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(185)), static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(28)));
			// 
			// lblBadValue
			// 
			this->lblBadValue->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblBadValue->Location = System::Drawing::Point(22, 2);
			this->lblBadValue->Name = L"lblBadValue";
			this->lblBadValue->Size = System::Drawing::Size(100, 36);
			this->lblBadValue->TabIndex = 46;
			this->lblBadValue->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->lblBadValue->Font = (gcnew System::Drawing::Font(L"Segoe UI Light", 20.0F, System::Drawing::FontStyle::Regular));
			this->lblBadValue->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(185)), static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(28)));
			this->lblBadValue->Text = L"0";
			this->lblBadValue->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// lblBadCaption
			// 
			this->lblBadCaption->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblBadCaption->Location = System::Drawing::Point(24, 36);
			this->lblBadCaption->Name = L"lblBadCaption";
			this->lblBadCaption->Size = System::Drawing::Size(98, 20);
			this->lblBadCaption->TabIndex = 47;
			this->lblBadCaption->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->lblBadCaption->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.5F, System::Drawing::FontStyle::Regular));
			this->lblBadCaption->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			this->lblBadCaption->Text = L"ใส่ผิด";
			this->lblBadCaption->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// lblBreakdown
			// 
			this->lblBreakdown->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblBreakdown->Location = System::Drawing::Point(18, 206);
			this->lblBreakdown->Name = L"lblBreakdown";
			this->lblBreakdown->Size = System::Drawing::Size(264, 18);
			this->lblBreakdown->TabIndex = 48;
			this->lblBreakdown->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->lblBreakdown->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 8.5F, System::Drawing::FontStyle::Regular));
			this->lblBreakdown->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->lblBreakdown->Text = L"ใส่ผิด — ในโซน 0  ·  นอกโซน 0";
			this->lblBreakdown->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// lblFps
			// 
			this->lblFps->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblFps->Location = System::Drawing::Point(18, 226);
			this->lblFps->Name = L"lblFps";
			this->lblFps->Size = System::Drawing::Size(264, 18);
			this->lblFps->TabIndex = 49;
			this->lblFps->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->lblFps->Font = (gcnew System::Drawing::Font(L"Consolas", 8.5F, System::Drawing::FontStyle::Regular));
			this->lblFps->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->lblFps->Text = L"FPS: –";
			this->lblFps->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// lblModel
			// 
			this->lblModel->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblModel->Location = System::Drawing::Point(18, 246);
			this->lblModel->Name = L"lblModel";
			this->lblModel->Size = System::Drawing::Size(264, 18);
			this->lblModel->TabIndex = 50;
			this->lblModel->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->lblModel->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.5F, System::Drawing::FontStyle::Regular));
			this->lblModel->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->lblModel->Text = L"โมเดล: กำลังโหลด…";
			this->lblModel->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// lblRef
			// 
			this->lblRef->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblRef->Location = System::Drawing::Point(18, 266);
			this->lblRef->Name = L"lblRef";
			this->lblRef->Size = System::Drawing::Size(264, 18);
			this->lblRef->TabIndex = 51;
			this->lblRef->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->lblRef->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.5F, System::Drawing::FontStyle::Regular));
			this->lblRef->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->lblRef->Text = L"เสื้ออ้างอิง: –";
			this->lblRef->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// pnlStage
			// 
			this->pnlStage->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->pnlStage->Location = System::Drawing::Point(0, 66);
			this->pnlStage->Name = L"pnlStage";
			this->pnlStage->Size = System::Drawing::Size(940, 774);
			this->pnlStage->TabIndex = 52;
			this->pnlStage->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->pnlStage->Dock = System::Windows::Forms::DockStyle::Fill;
			this->pnlStage->Padding = System::Windows::Forms::Padding(20, 20, 0, 20);
			// 
			// pnlStageCard
			// 
			this->pnlStageCard->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->pnlStageCard->Location = System::Drawing::Point(20, 20);
			this->pnlStageCard->Name = L"pnlStageCard";
			this->pnlStageCard->Size = System::Drawing::Size(920, 734);
			this->pnlStageCard->TabIndex = 53;
			this->pnlStageCard->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->pnlStageCard->Tag = L"dark";
			this->pnlStageCard->Dock = System::Windows::Forms::DockStyle::Fill;
			this->pnlStageCard->Padding = System::Windows::Forms::Padding(10, 10, 10, 6);
			// 
			// picView
			// 
			this->picView->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->picView->Location = System::Drawing::Point(10, 10);
			this->picView->Name = L"picView";
			this->picView->Size = System::Drawing::Size(900, 680);
			this->picView->TabIndex = 54;
			this->picView->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(12)), static_cast<System::Int32>(static_cast<System::Byte>(10)), static_cast<System::Int32>(static_cast<System::Byte>(9)));
			this->picView->Cursor = System::Windows::Forms::Cursors::Cross;
			this->picView->Dock = System::Windows::Forms::DockStyle::Fill;
			this->picView->SizeMode = System::Windows::Forms::PictureBoxSizeMode::Zoom;
			this->picView->TabStop = false;
			this->picView->MouseDown += gcnew System::Windows::Forms::MouseEventHandler(this, &MonitorForm::picView_MouseDown);
			this->picView->MouseMove += gcnew System::Windows::Forms::MouseEventHandler(this, &MonitorForm::picView_MouseMove);
			this->picView->MouseLeave += gcnew System::EventHandler(this, &MonitorForm::picView_MouseLeave);
			// 
			// lblHint
			// 
			this->lblHint->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblHint->Location = System::Drawing::Point(10, 690);
			this->lblHint->Name = L"lblHint";
			this->lblHint->Size = System::Drawing::Size(900, 34);
			this->lblHint->TabIndex = 55;
			this->lblHint->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->lblHint->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.75F, System::Drawing::FontStyle::Regular));
			this->lblHint->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(168)), static_cast<System::Int32>(static_cast<System::Byte>(162)), static_cast<System::Int32>(static_cast<System::Byte>(158)));
			this->lblHint->Text = L"  คลิกซ้าย = เพิ่มจุดของโซน   ·   คลิกขวา = ปิดรูปหลายเหลี่ยม   ·   Esc = ยกเลิก   ·   กรอบเส้นประ = บริเวณลำตัวที่ตรวจสี";
			this->lblHint->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			this->lblHint->Dock = System::Windows::Forms::DockStyle::Bottom;
			// 
			// tmrFrame
			// 
			this->tmrFrame->Interval = 33;
			this->tmrFrame->Tick += gcnew System::EventHandler(this, &MonitorForm::tmrFrame_Tick);
			// 
			// tmrCameraOpen
			// 
			this->tmrCameraOpen->Interval = 50;
			this->tmrCameraOpen->Tick += gcnew System::EventHandler(this, &MonitorForm::tmrCameraOpen_Tick);
			this->pnlHeader->Controls->Add(this->lblLogo);
			this->pnlHeader->Controls->Add(this->lblBrand);
			this->pnlHeader->Controls->Add(this->lblPageTitle);
			this->pnlHeader->Controls->Add(this->pnlChip);
			this->pnlHeader->Controls->Add(this->btnOpenSetup);
			this->pnlHeader->Controls->Add(this->btnOpenLog);
			this->pnlChip->Controls->Add(this->lblStatusChip);
			this->pnlSidebar->Controls->Add(this->cardSource);
			this->pnlSidebar->Controls->Add(this->cardZone);
			this->pnlSidebar->Controls->Add(this->cardControl);
			this->pnlSidebar->Controls->Add(this->cardStatus);
			this->cardSource->Controls->Add(this->cardSourceEyebrow);
			this->cardSource->Controls->Add(this->cardSourceTitle);
			this->cardSource->Controls->Add(this->cmbCamera);
			this->cardSource->Controls->Add(this->btnRefreshCam);
			this->cardSource->Controls->Add(this->btnFlipH);
			this->cardSource->Controls->Add(this->btnFlipV);
			this->cardSource->Controls->Add(this->lblSourceInfo);
			this->cardZone->Controls->Add(this->cardZoneEyebrow);
			this->cardZone->Controls->Add(this->cardZoneTitle);
			this->cardZone->Controls->Add(this->btnDrawZone);
			this->cardZone->Controls->Add(this->btnClearZone);
			this->cardZone->Controls->Add(this->lblZoneInfo);
			this->cardControl->Controls->Add(this->cardControlEyebrow);
			this->cardControl->Controls->Add(this->cardControlTitle);
			this->cardControl->Controls->Add(this->btnStart);
			this->cardControl->Controls->Add(this->btnStop);
			this->cardStatus->Controls->Add(this->cardStatusEyebrow);
			this->cardStatus->Controls->Add(this->cardStatusTitle);
			this->cardStatus->Controls->Add(this->tileTotal);
			this->cardStatus->Controls->Add(this->tileInZone);
			this->cardStatus->Controls->Add(this->tileOk);
			this->cardStatus->Controls->Add(this->tileBad);
			this->cardStatus->Controls->Add(this->lblBreakdown);
			this->cardStatus->Controls->Add(this->lblFps);
			this->cardStatus->Controls->Add(this->lblModel);
			this->cardStatus->Controls->Add(this->lblRef);
			this->tileTotal->Controls->Add(this->barTotal);
			this->tileTotal->Controls->Add(this->lblTotalValue);
			this->tileTotal->Controls->Add(this->lblTotalCaption);
			this->tileInZone->Controls->Add(this->barInZone);
			this->tileInZone->Controls->Add(this->lblInZoneValue);
			this->tileInZone->Controls->Add(this->lblInZoneCaption);
			this->tileOk->Controls->Add(this->barOk);
			this->tileOk->Controls->Add(this->lblOkValue);
			this->tileOk->Controls->Add(this->lblOkCaption);
			this->tileBad->Controls->Add(this->barBad);
			this->tileBad->Controls->Add(this->lblBadValue);
			this->tileBad->Controls->Add(this->lblBadCaption);
			this->pnlStage->Controls->Add(this->pnlStageCard);
			this->pnlStageCard->Controls->Add(this->picView);
			this->pnlStageCard->Controls->Add(this->lblHint);
			// 
			// MonitorForm
			// 
			this->AutoScaleDimensions = System::Drawing::SizeF(7, 15);
			this->AutoScaleMode = System::Windows::Forms::AutoScaleMode::Font;
			this->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->ClientSize = System::Drawing::Size(1280, 840);
			this->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F, System::Drawing::FontStyle::Regular));
			this->KeyPreview = true;
			this->MinimumSize = System::Drawing::Size(1180, 780);
			this->Name = L"MonitorForm";
			this->StartPosition = System::Windows::Forms::FormStartPosition::CenterScreen;
			this->Text = L"Uniform Access Guard — Monitor";
			this->Controls->Add(this->pnlStage);
			this->Controls->Add(this->pnlSidebar);
			this->Controls->Add(this->pnlHeaderRule);
			this->Controls->Add(this->pnlHeader);
			this->FormClosing += gcnew System::Windows::Forms::FormClosingEventHandler(this, &MonitorForm::MonitorForm_FormClosing);
			this->Load += gcnew System::EventHandler(this, &MonitorForm::MonitorForm_Load);
			this->Activated += gcnew System::EventHandler(this, &MonitorForm::MonitorForm_Activated);
			this->KeyDown += gcnew System::Windows::Forms::KeyEventHandler(this, &MonitorForm::MonitorForm_KeyDown);
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->picView))->EndInit();
			this->pnlHeader->ResumeLayout(false);
			this->pnlChip->ResumeLayout(false);
			this->pnlSidebar->ResumeLayout(false);
			this->cardSource->ResumeLayout(false);
			this->cardZone->ResumeLayout(false);
			this->cardControl->ResumeLayout(false);
			this->cardStatus->ResumeLayout(false);
			this->tileTotal->ResumeLayout(false);
			this->tileInZone->ResumeLayout(false);
			this->tileOk->ResumeLayout(false);
			this->tileBad->ResumeLayout(false);
			this->pnlStage->ResumeLayout(false);
			this->pnlStageCard->ResumeLayout(false);
			this->ResumeLayout(false);
		}
#pragma endregion

	private:
		System::Void MonitorForm_Load(System::Object^ sender, System::EventArgs^ e);
		System::Void MonitorForm_Activated(System::Object^ sender, System::EventArgs^ e);
		System::Void MonitorForm_FormClosing(System::Object^ sender, System::Windows::Forms::FormClosingEventArgs^ e);
		System::Void MonitorForm_KeyDown(System::Object^ sender, System::Windows::Forms::KeyEventArgs^ e);
		System::Void cmbCamera_DrawItem(System::Object^ sender, System::Windows::Forms::DrawItemEventArgs^ e);
		System::Void cmbCamera_SelectedIndexChanged(System::Object^ sender, System::EventArgs^ e);
		System::Void btnRefreshCam_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void btnFlipH_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void btnFlipV_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void tmrCameraOpen_Tick(System::Object^ sender, System::EventArgs^ e);
		System::Void btnDrawZone_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void btnClearZone_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void btnStart_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void btnStop_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void btnOpenSetup_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void btnOpenLog_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void tmrFrame_Tick(System::Object^ sender, System::EventArgs^ e);
		System::Void picView_MouseDown(System::Object^ sender, System::Windows::Forms::MouseEventArgs^ e);
		System::Void picView_MouseMove(System::Object^ sender, System::Windows::Forms::MouseEventArgs^ e);
		System::Void picView_MouseLeave(System::Object^ sender, System::EventArgs^ e);
	};
}
