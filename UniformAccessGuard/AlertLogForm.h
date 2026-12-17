#pragma once

// Keep OpenCV headers out of this Form header so Visual Studio 2026
// Windows Forms Designer can open AlertLogForm.h cleanly.

#include "UiTheme.h"

namespace UniformAccessGuard {

	ref class UniformSetupForm;

	using namespace System;
	using namespace System::ComponentModel;
	using namespace System::Collections;
	using namespace System::Windows::Forms;
	using namespace System::Data;
	using namespace System::Drawing;

	/// <summary>
	/// Form 3: Alert Log & Statistics - Violation table, evidence photo viewer,
	/// CSV export, sound toggle, and people-in-zone timeline chart.
	/// </summary>
	public ref class AlertLogForm : public System::Windows::Forms::Form
	{
	public:
		AlertLogForm(void)
		{
			InitializeComponent();
			UiTheme::Attach(this);
			m_lastEventCount = 0;
			m_lastEventsVersion = 0;
			m_lastHistoryVersion = 0;
			m_displayedEvidenceIndex = -1;
			m_displayedEvidencePath = nullptr;
			m_lastHasRef = false;
			m_lastThreshold = -1.0;
			m_lastLivePeople = -1;
			m_lastLiveViolation = false;
			m_isUpdatingGrid = false;
			m_form2 = nullptr;
		}

		// Can be called externally (e.g. from MonitorForm) to refresh immediately.
		void RefreshLog(bool selectLatest);

		// Registers the managed SystemSounds / SoundPlayer audio bridge for raiseAlert().
		static void EnsureAudioBridgeRegistered();

	protected:
		~AlertLogForm()
		{
			if (this->tmrRefresh != nullptr && this->tmrRefresh->Enabled)
			{
				this->tmrRefresh->Stop();
			}
			ReleasePreviewImages();
			if (components)
			{
				delete components;
			}
		}

	private:
		int m_lastEventCount;
		unsigned long long m_lastEventsVersion;
		unsigned long long m_lastHistoryVersion;
		int m_displayedEvidenceIndex;
		System::String^ m_displayedEvidencePath;
		bool m_lastHasRef;
		double m_lastThreshold;
		int m_lastLivePeople;
		bool m_lastLiveViolation;
		bool m_isUpdatingGrid;
		UniformSetupForm^ m_form2;

	private: System::Windows::Forms::Panel^ pnlHeader;
	private: System::Windows::Forms::Label^ lblLogo;
	private: System::Windows::Forms::Label^ lblBrand;
	private: System::Windows::Forms::Label^ lblPageTitle;
	private: System::Windows::Forms::Panel^ pnlHeaderRule;
	private: System::Windows::Forms::Button^ btnOpenForm2;
	private: System::Windows::Forms::Label^ lblHeaderBanner;
	private: System::Windows::Forms::Panel^ pnlLeft;
	private: System::Windows::Forms::Label^ cardEventsEyebrow;
	private: System::Windows::Forms::Label^ cardEventsTitle;
	private: System::Windows::Forms::Label^ lblEmptyState;
	private: System::Windows::Forms::DataGridView^ dgvAlerts;
	private: System::Windows::Forms::Panel^ pnlActions;
	private: System::Windows::Forms::Button^ btnExportCsv;
	private: System::Windows::Forms::Button^ btnClearLog;
	private: System::Windows::Forms::CheckBox^ chkSound;
	private: System::Windows::Forms::Button^ btnSimulate;
	private: System::Windows::Forms::Panel^ pnlRight;
	private: System::Windows::Forms::Panel^ grpEvidence;
	private: System::Windows::Forms::Label^ cardEvidenceEyebrow;
	private: System::Windows::Forms::Label^ cardEvidenceTitle;
	private: System::Windows::Forms::PictureBox^ picEvidence;
	private: System::Windows::Forms::Label^ lblEvidenceInfo;
	private: System::Windows::Forms::Panel^ grpStats;
	private: System::Windows::Forms::Label^ cardStatsEyebrow;
	private: System::Windows::Forms::Label^ cardStatsTitle;
	private: System::Windows::Forms::Label^ lblStatsSummary;
	private: System::Windows::Forms::PictureBox^ picStatsChart;
	private: System::Windows::Forms::Timer^ tmrRefresh;
	private: System::Windows::Forms::SaveFileDialog^ saveCsvDialog;
	private: System::Windows::Forms::DataGridViewTextBoxColumn^ colIndex;
	private: System::Windows::Forms::DataGridViewTextBoxColumn^ colTime;
	private: System::Windows::Forms::DataGridViewTextBoxColumn^ colPeopleInZone;
	private: System::Windows::Forms::DataGridViewTextBoxColumn^ colScore;
	private: System::Windows::Forms::DataGridViewTextBoxColumn^ colStatus;
	private: System::ComponentModel::IContainer^ components;

#pragma region Windows Form Designer generated code
		void InitializeComponent(void)
		{
			System::Windows::Forms::DataGridViewCellStyle^ headerStyle = (gcnew System::Windows::Forms::DataGridViewCellStyle());
			System::Windows::Forms::DataGridViewCellStyle^ rowStyle = (gcnew System::Windows::Forms::DataGridViewCellStyle());
			System::Windows::Forms::DataGridViewCellStyle^ altRowStyle = (gcnew System::Windows::Forms::DataGridViewCellStyle());
			System::Windows::Forms::DataGridViewCellStyle^ centerStyle = (gcnew System::Windows::Forms::DataGridViewCellStyle());
			System::Windows::Forms::DataGridViewCellStyle^ statusStyle = (gcnew System::Windows::Forms::DataGridViewCellStyle());
			this->components = (gcnew System::ComponentModel::Container());
			this->pnlHeader = (gcnew System::Windows::Forms::Panel());
			this->lblLogo = (gcnew System::Windows::Forms::Label());
			this->lblBrand = (gcnew System::Windows::Forms::Label());
			this->lblPageTitle = (gcnew System::Windows::Forms::Label());
			this->pnlHeaderRule = (gcnew System::Windows::Forms::Panel());
			this->btnOpenForm2 = (gcnew System::Windows::Forms::Button());
			this->lblHeaderBanner = (gcnew System::Windows::Forms::Label());
			this->pnlLeft = (gcnew System::Windows::Forms::Panel());
			this->cardEventsEyebrow = (gcnew System::Windows::Forms::Label());
			this->cardEventsTitle = (gcnew System::Windows::Forms::Label());
			this->lblEmptyState = (gcnew System::Windows::Forms::Label());
			this->dgvAlerts = (gcnew System::Windows::Forms::DataGridView());
			this->pnlActions = (gcnew System::Windows::Forms::Panel());
			this->btnExportCsv = (gcnew System::Windows::Forms::Button());
			this->btnClearLog = (gcnew System::Windows::Forms::Button());
			this->chkSound = (gcnew System::Windows::Forms::CheckBox());
			this->btnSimulate = (gcnew System::Windows::Forms::Button());
			this->pnlRight = (gcnew System::Windows::Forms::Panel());
			this->grpEvidence = (gcnew System::Windows::Forms::Panel());
			this->cardEvidenceEyebrow = (gcnew System::Windows::Forms::Label());
			this->cardEvidenceTitle = (gcnew System::Windows::Forms::Label());
			this->picEvidence = (gcnew System::Windows::Forms::PictureBox());
			this->lblEvidenceInfo = (gcnew System::Windows::Forms::Label());
			this->grpStats = (gcnew System::Windows::Forms::Panel());
			this->cardStatsEyebrow = (gcnew System::Windows::Forms::Label());
			this->cardStatsTitle = (gcnew System::Windows::Forms::Label());
			this->lblStatsSummary = (gcnew System::Windows::Forms::Label());
			this->picStatsChart = (gcnew System::Windows::Forms::PictureBox());
			this->tmrRefresh = (gcnew System::Windows::Forms::Timer(this->components));
			this->saveCsvDialog = (gcnew System::Windows::Forms::SaveFileDialog());
			this->colIndex = (gcnew System::Windows::Forms::DataGridViewTextBoxColumn());
			this->colTime = (gcnew System::Windows::Forms::DataGridViewTextBoxColumn());
			this->colPeopleInZone = (gcnew System::Windows::Forms::DataGridViewTextBoxColumn());
			this->colScore = (gcnew System::Windows::Forms::DataGridViewTextBoxColumn());
			this->colStatus = (gcnew System::Windows::Forms::DataGridViewTextBoxColumn());
			this->pnlHeader->SuspendLayout();
			this->pnlLeft->SuspendLayout();
			this->pnlActions->SuspendLayout();
			this->pnlRight->SuspendLayout();
			this->grpEvidence->SuspendLayout();
			this->grpStats->SuspendLayout();
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->dgvAlerts))->BeginInit();
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->picEvidence))->BeginInit();
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->picStatsChart))->BeginInit();
			this->SuspendLayout();
			// 
			// pnlHeader
			// 
			this->pnlHeader->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->pnlHeader->Location = System::Drawing::Point(0, 0);
			this->pnlHeader->Name = L"pnlHeader";
			this->pnlHeader->Size = System::Drawing::Size(1100, 64);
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
			this->lblPageTitle->Text = L"บันทึกการแจ้งเตือน  ·  Alert Log";
			this->lblPageTitle->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// pnlHeaderRule
			// 
			this->pnlHeaderRule->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->pnlHeaderRule->Location = System::Drawing::Point(0, 64);
			this->pnlHeaderRule->Name = L"pnlHeaderRule";
			this->pnlHeaderRule->Size = System::Drawing::Size(1100, 2);
			this->pnlHeaderRule->TabIndex = 4;
			this->pnlHeaderRule->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->pnlHeaderRule->Dock = System::Windows::Forms::DockStyle::Top;
			// 
			// btnOpenForm2
			// 
			this->btnOpenForm2->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Right);
			this->btnOpenForm2->Location = System::Drawing::Point(920, 14);
			this->btnOpenForm2->Name = L"btnOpenForm2";
			this->btnOpenForm2->Size = System::Drawing::Size(160, 36);
			this->btnOpenForm2->TabIndex = 5;
			this->btnOpenForm2->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(41)), static_cast<System::Int32>(static_cast<System::Byte>(37)), static_cast<System::Int32>(static_cast<System::Byte>(36)));
			this->btnOpenForm2->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnOpenForm2->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			this->btnOpenForm2->FlatAppearance->BorderSize = 1;
			this->btnOpenForm2->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->btnOpenForm2->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->btnOpenForm2->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnOpenForm2->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.0F, System::Drawing::FontStyle::Regular));
			this->btnOpenForm2->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnOpenForm2->Text = L"ตั้งค่าเสื้อ  (Form 2)";
			this->btnOpenForm2->UseVisualStyleBackColor = false;
			this->btnOpenForm2->Click += gcnew System::EventHandler(this, &AlertLogForm::btnOpenForm2_Click);
			// 
			// lblHeaderBanner
			// 
			this->lblHeaderBanner->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left | System::Windows::Forms::AnchorStyles::Right);
			this->lblHeaderBanner->Location = System::Drawing::Point(20, 86);
			this->lblHeaderBanner->Name = L"lblHeaderBanner";
			this->lblHeaderBanner->Size = System::Drawing::Size(1060, 36);
			this->lblHeaderBanner->TabIndex = 6;
			this->lblHeaderBanner->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(236)), static_cast<System::Int32>(static_cast<System::Byte>(253)), static_cast<System::Int32>(static_cast<System::Byte>(245)));
			this->lblHeaderBanner->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.0F, System::Drawing::FontStyle::Regular));
			this->lblHeaderBanner->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(6)), static_cast<System::Int32>(static_cast<System::Byte>(95)), static_cast<System::Int32>(static_cast<System::Byte>(70)));
			this->lblHeaderBanner->Text = L"  บันทึกการแจ้งเตือนและสถิติ";
			this->lblHeaderBanner->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// pnlLeft
			// 
			this->pnlLeft->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Bottom | System::Windows::Forms::AnchorStyles::Left | System::Windows::Forms::AnchorStyles::Right);
			this->pnlLeft->Location = System::Drawing::Point(20, 134);
			this->pnlLeft->Name = L"pnlLeft";
			this->pnlLeft->Size = System::Drawing::Size(620, 566);
			this->pnlLeft->TabIndex = 7;
			this->pnlLeft->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->pnlLeft->Tag = L"card";
			// 
			// cardEventsEyebrow
			// 
			this->cardEventsEyebrow->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->cardEventsEyebrow->Location = System::Drawing::Point(18, 14);
			this->cardEventsEyebrow->Name = L"cardEventsEyebrow";
			this->cardEventsEyebrow->Size = System::Drawing::Size(584, 16);
			this->cardEventsEyebrow->TabIndex = 8;
			this->cardEventsEyebrow->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->cardEventsEyebrow->Font = (gcnew System::Drawing::Font(L"Segoe UI", 7.5F, System::Drawing::FontStyle::Bold));
			this->cardEventsEyebrow->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->cardEventsEyebrow->Text = L"01  ·  EVENTS";
			this->cardEventsEyebrow->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// cardEventsTitle
			// 
			this->cardEventsTitle->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->cardEventsTitle->Location = System::Drawing::Point(18, 30);
			this->cardEventsTitle->Name = L"cardEventsTitle";
			this->cardEventsTitle->Size = System::Drawing::Size(584, 24);
			this->cardEventsTitle->TabIndex = 9;
			this->cardEventsTitle->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->cardEventsTitle->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 11.0F, System::Drawing::FontStyle::Regular));
			this->cardEventsTitle->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->cardEventsTitle->Text = L"รายการแจ้งเตือน";
			this->cardEventsTitle->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// lblEmptyState
			// 
			this->lblEmptyState->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left | System::Windows::Forms::AnchorStyles::Right);
			this->lblEmptyState->Location = System::Drawing::Point(18, 104);
			this->lblEmptyState->Name = L"lblEmptyState";
			this->lblEmptyState->Size = System::Drawing::Size(584, 150);
			this->lblEmptyState->TabIndex = 10;
			this->lblEmptyState->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->lblEmptyState->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.5F, System::Drawing::FontStyle::Regular));
			this->lblEmptyState->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			this->lblEmptyState->Text = L"ยังไม่มีการแจ้งเตือน\nระบบจะบันทึกอัตโนมัติเมื่อพบคนอยู่ในโซนอันตรายติดกัน ≥ 5 เฟรม";
			this->lblEmptyState->TextAlign = System::Drawing::ContentAlignment::MiddleCenter;
			// 
			// dgvAlerts
			// 
			this->dgvAlerts->AllowUserToAddRows = false;
			this->dgvAlerts->AllowUserToDeleteRows = false;
			this->dgvAlerts->AllowUserToResizeRows = false;
			this->dgvAlerts->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Bottom | System::Windows::Forms::AnchorStyles::Left | System::Windows::Forms::AnchorStyles::Right);
			this->dgvAlerts->Location = System::Drawing::Point(18, 64);
			this->dgvAlerts->Name = L"dgvAlerts";
			this->dgvAlerts->Size = System::Drawing::Size(584, 436);
			this->dgvAlerts->TabIndex = 11;
			this->dgvAlerts->BackgroundColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->dgvAlerts->BorderStyle = System::Windows::Forms::BorderStyle::None;
			this->dgvAlerts->CellBorderStyle = System::Windows::Forms::DataGridViewCellBorderStyle::SingleHorizontal;
			this->dgvAlerts->ColumnHeadersBorderStyle = System::Windows::Forms::DataGridViewHeaderBorderStyle::None;
			headerStyle->Alignment = System::Windows::Forms::DataGridViewContentAlignment::MiddleCenter;
			headerStyle->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			headerStyle->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.0F, System::Drawing::FontStyle::Regular));
			headerStyle->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			headerStyle->SelectionBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			headerStyle->SelectionForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			rowStyle->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			rowStyle->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.5F, System::Drawing::FontStyle::Regular));
			rowStyle->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			rowStyle->SelectionBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(254)), static_cast<System::Int32>(static_cast<System::Byte>(243)), static_cast<System::Int32>(static_cast<System::Byte>(199)));
			rowStyle->SelectionForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			altRowStyle->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(252)), static_cast<System::Int32>(static_cast<System::Byte>(252)), static_cast<System::Int32>(static_cast<System::Byte>(251)));
			statusStyle->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(185)), static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(28)));
			statusStyle->SelectionForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(185)), static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(28)));
			statusStyle->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.5F, System::Drawing::FontStyle::Regular));
			centerStyle->Alignment = System::Windows::Forms::DataGridViewContentAlignment::MiddleCenter;
			statusStyle->Alignment = System::Windows::Forms::DataGridViewContentAlignment::MiddleCenter;
			this->dgvAlerts->ColumnHeadersDefaultCellStyle = headerStyle;
			this->dgvAlerts->ColumnHeadersHeight = 40;
			this->dgvAlerts->ColumnHeadersHeightSizeMode = System::Windows::Forms::DataGridViewColumnHeadersHeightSizeMode::DisableResizing;
			this->dgvAlerts->DefaultCellStyle = rowStyle;
			this->dgvAlerts->AlternatingRowsDefaultCellStyle = altRowStyle;
			this->dgvAlerts->EnableHeadersVisualStyles = false;
			this->dgvAlerts->GridColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(240)), static_cast<System::Int32>(static_cast<System::Byte>(239)), static_cast<System::Int32>(static_cast<System::Byte>(238)));
			this->dgvAlerts->MultiSelect = false;
			this->dgvAlerts->ReadOnly = true;
			this->dgvAlerts->RowHeadersVisible = false;
			this->dgvAlerts->RowTemplate->Height = 38;
			this->dgvAlerts->SelectionMode = System::Windows::Forms::DataGridViewSelectionMode::FullRowSelect;
			// 
			// colIndex
			// 
			this->colIndex->DefaultCellStyle = centerStyle;
			this->colIndex->HeaderText = L"#";
			this->colIndex->Name = L"colIndex";
			this->colIndex->ReadOnly = true;
			this->colIndex->SortMode = System::Windows::Forms::DataGridViewColumnSortMode::NotSortable;
			this->colIndex->Width = 44;
			// 
			// colTime
			// 
			this->colTime->DefaultCellStyle = centerStyle;
			this->colTime->HeaderText = L"เวลา";
			this->colTime->Name = L"colTime";
			this->colTime->ReadOnly = true;
			this->colTime->SortMode = System::Windows::Forms::DataGridViewColumnSortMode::NotSortable;
			this->colTime->Width = 96;
			// 
			// colPeopleInZone
			// 
			this->colPeopleInZone->DefaultCellStyle = centerStyle;
			this->colPeopleInZone->HeaderText = L"คนในโซน";
			this->colPeopleInZone->Name = L"colPeopleInZone";
			this->colPeopleInZone->ReadOnly = true;
			this->colPeopleInZone->SortMode = System::Windows::Forms::DataGridViewColumnSortMode::NotSortable;
			this->colPeopleInZone->Width = 82;
			// 
			// colScore
			// 
			this->colScore->DefaultCellStyle = centerStyle;
			this->colScore->HeaderText = L"คะแนน";
			this->colScore->Name = L"colScore";
			this->colScore->ReadOnly = true;
			this->colScore->SortMode = System::Windows::Forms::DataGridViewColumnSortMode::NotSortable;
			this->colScore->Width = 76;
			// 
			// colStatus
			// 
			this->colStatus->AutoSizeMode = System::Windows::Forms::DataGridViewAutoSizeColumnMode::Fill;
			this->colStatus->DefaultCellStyle = statusStyle;
			this->colStatus->HeaderText = L"สถานะ";
			this->colStatus->Name = L"colStatus";
			this->colStatus->ReadOnly = true;
			this->colStatus->SortMode = System::Windows::Forms::DataGridViewColumnSortMode::NotSortable;
			this->dgvAlerts->Columns->AddRange(gcnew cli::array<System::Windows::Forms::DataGridViewColumn^>(5) {
				this->colIndex, this->colTime, this->colPeopleInZone, this->colScore, this->colStatus
			});
			this->dgvAlerts->SelectionChanged += gcnew System::EventHandler(this, &AlertLogForm::dgvAlerts_SelectionChanged);
			// 
			// pnlActions
			// 
			this->pnlActions->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Bottom | System::Windows::Forms::AnchorStyles::Left | System::Windows::Forms::AnchorStyles::Right);
			this->pnlActions->Location = System::Drawing::Point(18, 510);
			this->pnlActions->Name = L"pnlActions";
			this->pnlActions->Size = System::Drawing::Size(584, 44);
			this->pnlActions->TabIndex = 12;
			this->pnlActions->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			// 
			// btnExportCsv
			// 
			this->btnExportCsv->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->btnExportCsv->Location = System::Drawing::Point(0, 2);
			this->btnExportCsv->Name = L"btnExportCsv";
			this->btnExportCsv->Size = System::Drawing::Size(124, 40);
			this->btnExportCsv->TabIndex = 13;
			this->btnExportCsv->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->btnExportCsv->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnExportCsv->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->btnExportCsv->FlatAppearance->BorderSize = 1;
			this->btnExportCsv->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->btnExportCsv->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->btnExportCsv->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnExportCsv->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.5F, System::Drawing::FontStyle::Regular));
			this->btnExportCsv->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->btnExportCsv->Text = L"ส่งออก CSV";
			this->btnExportCsv->UseVisualStyleBackColor = false;
			this->btnExportCsv->Click += gcnew System::EventHandler(this, &AlertLogForm::btnExportCsv_Click);
			// 
			// btnClearLog
			// 
			this->btnClearLog->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->btnClearLog->Location = System::Drawing::Point(132, 2);
			this->btnClearLog->Name = L"btnClearLog";
			this->btnClearLog->Size = System::Drawing::Size(104, 40);
			this->btnClearLog->TabIndex = 14;
			this->btnClearLog->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->btnClearLog->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnClearLog->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(214)), static_cast<System::Int32>(static_cast<System::Byte>(211)), static_cast<System::Int32>(static_cast<System::Byte>(209)));
			this->btnClearLog->FlatAppearance->BorderSize = 1;
			this->btnClearLog->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnClearLog->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnClearLog->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnClearLog->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.5F, System::Drawing::FontStyle::Regular));
			this->btnClearLog->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->btnClearLog->Text = L"ล้างบันทึก";
			this->btnClearLog->UseVisualStyleBackColor = false;
			this->btnClearLog->Click += gcnew System::EventHandler(this, &AlertLogForm::btnClearLog_Click);
			// 
			// chkSound
			// 
			this->chkSound->Location = System::Drawing::Point(248, 11);
			this->chkSound->Name = L"chkSound";
			this->chkSound->Size = System::Drawing::Size(96, 22);
			this->chkSound->TabIndex = 15;
			this->chkSound->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->chkSound->Checked = true;
			this->chkSound->CheckState = System::Windows::Forms::CheckState::Checked;
			this->chkSound->Cursor = System::Windows::Forms::Cursors::Hand;
			this->chkSound->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F, System::Drawing::FontStyle::Regular));
			this->chkSound->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->chkSound->Text = L"เสียงเตือน";
			this->chkSound->CheckedChanged += gcnew System::EventHandler(this, &AlertLogForm::chkSound_CheckedChanged);
			// 
			// btnSimulate
			// 
			this->btnSimulate->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Right);
			this->btnSimulate->Location = System::Drawing::Point(444, 2);
			this->btnSimulate->Name = L"btnSimulate";
			this->btnSimulate->Size = System::Drawing::Size(140, 40);
			this->btnSimulate->TabIndex = 16;
			this->btnSimulate->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->btnSimulate->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnSimulate->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(214)), static_cast<System::Int32>(static_cast<System::Byte>(211)), static_cast<System::Int32>(static_cast<System::Byte>(209)));
			this->btnSimulate->FlatAppearance->BorderSize = 1;
			this->btnSimulate->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnSimulate->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnSimulate->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnSimulate->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.5F, System::Drawing::FontStyle::Regular));
			this->btnSimulate->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->btnSimulate->Text = L"จำลองแจ้งเตือน";
			this->btnSimulate->UseVisualStyleBackColor = false;
			this->btnSimulate->Click += gcnew System::EventHandler(this, &AlertLogForm::btnSimulate_Click);
			// 
			// pnlRight
			// 
			this->pnlRight->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Bottom | System::Windows::Forms::AnchorStyles::Right);
			this->pnlRight->Location = System::Drawing::Point(652, 134);
			this->pnlRight->Name = L"pnlRight";
			this->pnlRight->Size = System::Drawing::Size(428, 566);
			this->pnlRight->TabIndex = 17;
			this->pnlRight->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			// 
			// grpEvidence
			// 
			this->grpEvidence->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Bottom | System::Windows::Forms::AnchorStyles::Left | System::Windows::Forms::AnchorStyles::Right);
			this->grpEvidence->Location = System::Drawing::Point(0, 0);
			this->grpEvidence->Name = L"grpEvidence";
			this->grpEvidence->Size = System::Drawing::Size(428, 316);
			this->grpEvidence->TabIndex = 18;
			this->grpEvidence->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->grpEvidence->Tag = L"card";
			// 
			// cardEvidenceEyebrow
			// 
			this->cardEvidenceEyebrow->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->cardEvidenceEyebrow->Location = System::Drawing::Point(18, 14);
			this->cardEvidenceEyebrow->Name = L"cardEvidenceEyebrow";
			this->cardEvidenceEyebrow->Size = System::Drawing::Size(392, 16);
			this->cardEvidenceEyebrow->TabIndex = 19;
			this->cardEvidenceEyebrow->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->cardEvidenceEyebrow->Font = (gcnew System::Drawing::Font(L"Segoe UI", 7.5F, System::Drawing::FontStyle::Bold));
			this->cardEvidenceEyebrow->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->cardEvidenceEyebrow->Text = L"02  ·  EVIDENCE";
			this->cardEvidenceEyebrow->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// cardEvidenceTitle
			// 
			this->cardEvidenceTitle->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->cardEvidenceTitle->Location = System::Drawing::Point(18, 30);
			this->cardEvidenceTitle->Name = L"cardEvidenceTitle";
			this->cardEvidenceTitle->Size = System::Drawing::Size(392, 24);
			this->cardEvidenceTitle->TabIndex = 20;
			this->cardEvidenceTitle->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->cardEvidenceTitle->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 11.0F, System::Drawing::FontStyle::Regular));
			this->cardEvidenceTitle->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->cardEvidenceTitle->Text = L"ภาพหลักฐานของรายการที่เลือก";
			this->cardEvidenceTitle->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// picEvidence
			// 
			this->picEvidence->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Bottom | System::Windows::Forms::AnchorStyles::Left | System::Windows::Forms::AnchorStyles::Right);
			this->picEvidence->Location = System::Drawing::Point(18, 62);
			this->picEvidence->Name = L"picEvidence";
			this->picEvidence->Size = System::Drawing::Size(392, 214);
			this->picEvidence->TabIndex = 21;
			this->picEvidence->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->picEvidence->SizeMode = System::Windows::Forms::PictureBoxSizeMode::Zoom;
			this->picEvidence->TabStop = false;
			// 
			// lblEvidenceInfo
			// 
			this->lblEvidenceInfo->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Bottom | System::Windows::Forms::AnchorStyles::Left | System::Windows::Forms::AnchorStyles::Right);
			this->lblEvidenceInfo->Location = System::Drawing::Point(18, 282);
			this->lblEvidenceInfo->Name = L"lblEvidenceInfo";
			this->lblEvidenceInfo->Size = System::Drawing::Size(392, 22);
			this->lblEvidenceInfo->TabIndex = 22;
			this->lblEvidenceInfo->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->lblEvidenceInfo->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.5F, System::Drawing::FontStyle::Regular));
			this->lblEvidenceInfo->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			this->lblEvidenceInfo->Text = L"ยังไม่ได้เลือกรายการ — คลิกแถวในตารางเพื่อดูภาพหลักฐาน";
			this->lblEvidenceInfo->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// grpStats
			// 
			this->grpStats->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Bottom | System::Windows::Forms::AnchorStyles::Left | System::Windows::Forms::AnchorStyles::Right);
			this->grpStats->Location = System::Drawing::Point(0, 328);
			this->grpStats->Name = L"grpStats";
			this->grpStats->Size = System::Drawing::Size(428, 238);
			this->grpStats->TabIndex = 23;
			this->grpStats->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->grpStats->Tag = L"card";
			// 
			// cardStatsEyebrow
			// 
			this->cardStatsEyebrow->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->cardStatsEyebrow->Location = System::Drawing::Point(18, 14);
			this->cardStatsEyebrow->Name = L"cardStatsEyebrow";
			this->cardStatsEyebrow->Size = System::Drawing::Size(392, 16);
			this->cardStatsEyebrow->TabIndex = 24;
			this->cardStatsEyebrow->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->cardStatsEyebrow->Font = (gcnew System::Drawing::Font(L"Segoe UI", 7.5F, System::Drawing::FontStyle::Bold));
			this->cardStatsEyebrow->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->cardStatsEyebrow->Text = L"03  ·  STATISTICS";
			this->cardStatsEyebrow->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// cardStatsTitle
			// 
			this->cardStatsTitle->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->cardStatsTitle->Location = System::Drawing::Point(18, 30);
			this->cardStatsTitle->Name = L"cardStatsTitle";
			this->cardStatsTitle->Size = System::Drawing::Size(392, 24);
			this->cardStatsTitle->TabIndex = 25;
			this->cardStatsTitle->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->cardStatsTitle->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 11.0F, System::Drawing::FontStyle::Regular));
			this->cardStatsTitle->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->cardStatsTitle->Text = L"จำนวนคนในโซนตามเวลา";
			this->cardStatsTitle->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// lblStatsSummary
			// 
			this->lblStatsSummary->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left | System::Windows::Forms::AnchorStyles::Right);
			this->lblStatsSummary->Location = System::Drawing::Point(18, 58);
			this->lblStatsSummary->Name = L"lblStatsSummary";
			this->lblStatsSummary->Size = System::Drawing::Size(392, 20);
			this->lblStatsSummary->TabIndex = 26;
			this->lblStatsSummary->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->lblStatsSummary->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.0F, System::Drawing::FontStyle::Regular));
			this->lblStatsSummary->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(68)), static_cast<System::Int32>(static_cast<System::Byte>(64)), static_cast<System::Int32>(static_cast<System::Byte>(60)));
			this->lblStatsSummary->Text = L"แจ้งเตือนวันนี้: 0 ครั้ง  ·  คนในโซนสูงสุด: 0";
			this->lblStatsSummary->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// picStatsChart
			// 
			this->picStatsChart->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Bottom | System::Windows::Forms::AnchorStyles::Left | System::Windows::Forms::AnchorStyles::Right);
			this->picStatsChart->Location = System::Drawing::Point(18, 82);
			this->picStatsChart->Name = L"picStatsChart";
			this->picStatsChart->Size = System::Drawing::Size(392, 142);
			this->picStatsChart->TabIndex = 27;
			this->picStatsChart->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->picStatsChart->SizeMode = System::Windows::Forms::PictureBoxSizeMode::StretchImage;
			this->picStatsChart->TabStop = false;
			this->picStatsChart->Resize += gcnew System::EventHandler(this, &AlertLogForm::picStatsChart_Resize);
			// 
			// tmrRefresh
			// 
			this->tmrRefresh->Interval = 500;
			this->tmrRefresh->Tick += gcnew System::EventHandler(this, &AlertLogForm::tmrRefresh_Tick);
			// 
			// saveCsvDialog
			// 
			this->saveCsvDialog->DefaultExt = L"csv";
			this->saveCsvDialog->Filter = L"CSV Files (*.csv)|*.csv|All Files (*.*)|*.*";
			this->saveCsvDialog->RestoreDirectory = true;
			this->saveCsvDialog->Title = L"ส่งออกบันทึกการแจ้งเตือนเป็น CSV";
			this->pnlHeader->Controls->Add(this->lblLogo);
			this->pnlHeader->Controls->Add(this->lblBrand);
			this->pnlHeader->Controls->Add(this->lblPageTitle);
			this->pnlHeader->Controls->Add(this->btnOpenForm2);
			this->pnlLeft->Controls->Add(this->cardEventsEyebrow);
			this->pnlLeft->Controls->Add(this->cardEventsTitle);
			this->pnlLeft->Controls->Add(this->lblEmptyState);
			this->pnlLeft->Controls->Add(this->dgvAlerts);
			this->pnlLeft->Controls->Add(this->pnlActions);
			this->pnlActions->Controls->Add(this->btnExportCsv);
			this->pnlActions->Controls->Add(this->btnClearLog);
			this->pnlActions->Controls->Add(this->chkSound);
			this->pnlActions->Controls->Add(this->btnSimulate);
			this->pnlRight->Controls->Add(this->grpEvidence);
			this->pnlRight->Controls->Add(this->grpStats);
			this->grpEvidence->Controls->Add(this->cardEvidenceEyebrow);
			this->grpEvidence->Controls->Add(this->cardEvidenceTitle);
			this->grpEvidence->Controls->Add(this->picEvidence);
			this->grpEvidence->Controls->Add(this->lblEvidenceInfo);
			this->grpStats->Controls->Add(this->cardStatsEyebrow);
			this->grpStats->Controls->Add(this->cardStatsTitle);
			this->grpStats->Controls->Add(this->lblStatsSummary);
			this->grpStats->Controls->Add(this->picStatsChart);
			// 
			// AlertLogForm
			// 
			this->AutoScaleDimensions = System::Drawing::SizeF(7, 15);
			this->AutoScaleMode = System::Windows::Forms::AutoScaleMode::Font;
			this->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->ClientSize = System::Drawing::Size(1100, 720);
			this->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F, System::Drawing::FontStyle::Regular));
			this->MinimumSize = System::Drawing::Size(1020, 680);
			this->Name = L"AlertLogForm";
			this->StartPosition = System::Windows::Forms::FormStartPosition::CenterScreen;
			this->Text = L"Alert Log & Statistics";
			this->Controls->Add(this->pnlRight);
			this->Controls->Add(this->pnlLeft);
			this->Controls->Add(this->lblHeaderBanner);
			this->Controls->Add(this->pnlHeaderRule);
			this->Controls->Add(this->pnlHeader);
			this->FormClosing += gcnew System::Windows::Forms::FormClosingEventHandler(this, &AlertLogForm::AlertLogForm_FormClosing);
			this->Load += gcnew System::EventHandler(this, &AlertLogForm::AlertLogForm_Load);
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->dgvAlerts))->EndInit();
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->picEvidence))->EndInit();
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->picStatsChart))->EndInit();
			this->pnlHeader->ResumeLayout(false);
			this->pnlLeft->ResumeLayout(false);
			this->pnlActions->ResumeLayout(false);
			this->pnlRight->ResumeLayout(false);
			this->grpEvidence->ResumeLayout(false);
			this->grpStats->ResumeLayout(false);
			this->ResumeLayout(false);
		}
#pragma endregion

	private:
		void ReleasePreviewImages();
		void UpdateHeaderBanner();
		void TryLoadSavedUniformReference();
		void PopulateGrid(bool selectLatest);
		void UpdateSelectedEvidence();
		void UpdateStatisticsAndChart();

		System::Void AlertLogForm_Load(System::Object^ sender, System::EventArgs^ e);
		System::Void AlertLogForm_FormClosing(System::Object^ sender, System::Windows::Forms::FormClosingEventArgs^ e);
		System::Void dgvAlerts_SelectionChanged(System::Object^ sender, System::EventArgs^ e);
		System::Void btnOpenForm2_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void btnExportCsv_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void btnClearLog_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void chkSound_CheckedChanged(System::Object^ sender, System::EventArgs^ e);
		System::Void btnSimulate_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void tmrRefresh_Tick(System::Object^ sender, System::EventArgs^ e);
		System::Void picStatsChart_Resize(System::Object^ sender, System::EventArgs^ e);
	};
}
