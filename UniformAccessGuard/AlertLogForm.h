#pragma once

// Keep OpenCV headers out of this Form header so Visual Studio 2026
// Windows Forms Designer can open AlertLogForm.h cleanly.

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
			m_lastEventCount = 0;
			m_lastEventsVersion = 0;
			m_lastHistoryVersion = 0;
			m_displayedEvidenceIndex = -1;
			m_displayedEvidencePath = nullptr;
			m_lastHasRef = false;
			m_lastThreshold = -1.0;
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
		bool m_isUpdatingGrid;
		UniformSetupForm^ m_form2;

	private: System::Windows::Forms::Label^ lblHeaderBanner;
	private: System::Windows::Forms::Button^ btnOpenForm2;
	private: System::Windows::Forms::Panel^ pnlLeft;
	private: System::Windows::Forms::DataGridView^ dgvAlerts;
	private: System::Windows::Forms::DataGridViewTextBoxColumn^ colIndex;
	private: System::Windows::Forms::DataGridViewTextBoxColumn^ colTime;
	private: System::Windows::Forms::DataGridViewTextBoxColumn^ colPeopleInZone;
	private: System::Windows::Forms::DataGridViewTextBoxColumn^ colScore;
	private: System::Windows::Forms::DataGridViewTextBoxColumn^ colStatus;
	private: System::Windows::Forms::Panel^ pnlActions;
	private: System::Windows::Forms::Button^ btnExportCsv;
	private: System::Windows::Forms::Button^ btnClearLog;
	private: System::Windows::Forms::CheckBox^ chkSound;
	private: System::Windows::Forms::Button^ btnSimulate;
	private: System::Windows::Forms::Panel^ pnlRight;
	private: System::Windows::Forms::GroupBox^ grpEvidence;
	private: System::Windows::Forms::PictureBox^ picEvidence;
	private: System::Windows::Forms::Label^ lblEvidenceInfo;
	private: System::Windows::Forms::GroupBox^ grpStats;
	private: System::Windows::Forms::Label^ lblStatsSummary;
	private: System::Windows::Forms::PictureBox^ picStatsChart;
	private: System::Windows::Forms::Timer^ tmrRefresh;
	private: System::Windows::Forms::SaveFileDialog^ saveCsvDialog;
	private: System::ComponentModel::IContainer^ components;

#pragma region Windows Form Designer generated code
		void InitializeComponent(void)
		{
			this->components = (gcnew System::ComponentModel::Container());
			System::Windows::Forms::DataGridViewCellStyle^ headerStyle = (gcnew System::Windows::Forms::DataGridViewCellStyle());
			System::Windows::Forms::DataGridViewCellStyle^ rowStyle = (gcnew System::Windows::Forms::DataGridViewCellStyle());
			System::Windows::Forms::DataGridViewCellStyle^ altRowStyle = (gcnew System::Windows::Forms::DataGridViewCellStyle());
			System::Windows::Forms::DataGridViewCellStyle^ centerStyle = (gcnew System::Windows::Forms::DataGridViewCellStyle());
			System::Windows::Forms::DataGridViewCellStyle^ statusStyle = (gcnew System::Windows::Forms::DataGridViewCellStyle());

			this->lblHeaderBanner = (gcnew System::Windows::Forms::Label());
			this->btnOpenForm2 = (gcnew System::Windows::Forms::Button());
			this->pnlLeft = (gcnew System::Windows::Forms::Panel());
			this->dgvAlerts = (gcnew System::Windows::Forms::DataGridView());
			this->colIndex = (gcnew System::Windows::Forms::DataGridViewTextBoxColumn());
			this->colTime = (gcnew System::Windows::Forms::DataGridViewTextBoxColumn());
			this->colPeopleInZone = (gcnew System::Windows::Forms::DataGridViewTextBoxColumn());
			this->colScore = (gcnew System::Windows::Forms::DataGridViewTextBoxColumn());
			this->colStatus = (gcnew System::Windows::Forms::DataGridViewTextBoxColumn());
			this->pnlActions = (gcnew System::Windows::Forms::Panel());
			this->btnExportCsv = (gcnew System::Windows::Forms::Button());
			this->btnClearLog = (gcnew System::Windows::Forms::Button());
			this->chkSound = (gcnew System::Windows::Forms::CheckBox());
			this->btnSimulate = (gcnew System::Windows::Forms::Button());
			this->pnlRight = (gcnew System::Windows::Forms::Panel());
			this->grpEvidence = (gcnew System::Windows::Forms::GroupBox());
			this->picEvidence = (gcnew System::Windows::Forms::PictureBox());
			this->lblEvidenceInfo = (gcnew System::Windows::Forms::Label());
			this->grpStats = (gcnew System::Windows::Forms::GroupBox());
			this->lblStatsSummary = (gcnew System::Windows::Forms::Label());
			this->picStatsChart = (gcnew System::Windows::Forms::PictureBox());
			this->tmrRefresh = (gcnew System::Windows::Forms::Timer(this->components));
			this->saveCsvDialog = (gcnew System::Windows::Forms::SaveFileDialog());

			this->pnlLeft->SuspendLayout();
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->dgvAlerts))->BeginInit();
			this->pnlActions->SuspendLayout();
			this->pnlRight->SuspendLayout();
			this->grpEvidence->SuspendLayout();
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->picEvidence))->BeginInit();
			this->grpStats->SuspendLayout();
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->picStatsChart))->BeginInit();
			this->SuspendLayout();

			//
			// lblHeaderBanner
			//
			this->lblHeaderBanner->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(((System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left)
				| System::Windows::Forms::AnchorStyles::Right));
			this->lblHeaderBanner->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(254)), static_cast<System::Int32>(static_cast<System::Byte>(242)),
				static_cast<System::Int32>(static_cast<System::Byte>(242)));
			this->lblHeaderBanner->BorderStyle = System::Windows::Forms::BorderStyle::FixedSingle;
			this->lblHeaderBanner->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F, System::Drawing::FontStyle::Bold));
			this->lblHeaderBanner->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(153)), static_cast<System::Int32>(static_cast<System::Byte>(27)),
				static_cast<System::Int32>(static_cast<System::Byte>(27)));
			this->lblHeaderBanner->Location = System::Drawing::Point(16, 10);
			this->lblHeaderBanner->Name = L"lblHeaderBanner";
			this->lblHeaderBanner->Padding = System::Windows::Forms::Padding(8, 0, 8, 0);
			this->lblHeaderBanner->Size = System::Drawing::Size(852, 30);
			this->lblHeaderBanner->TabIndex = 0;
			this->lblHeaderBanner->Text = L"บันทึกการแจ้งเตือนและสถิติ — อ้างอิงจาก Form 2: ยังไม่ได้ตั้งค่า";
			this->lblHeaderBanner->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;

			//
			// btnOpenForm2
			//
			this->btnOpenForm2->Anchor = static_cast<System::Windows::Forms::AnchorStyles>((System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Right));
			this->btnOpenForm2->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(51)), static_cast<System::Int32>(static_cast<System::Byte>(65)),
				static_cast<System::Int32>(static_cast<System::Byte>(85)));
			this->btnOpenForm2->FlatAppearance->BorderSize = 0;
			this->btnOpenForm2->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnOpenForm2->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.75F, System::Drawing::FontStyle::Bold));
			this->btnOpenForm2->ForeColor = System::Drawing::Color::White;
			this->btnOpenForm2->Location = System::Drawing::Point(876, 10);
			this->btnOpenForm2->Name = L"btnOpenForm2";
			this->btnOpenForm2->Size = System::Drawing::Size(168, 30);
			this->btnOpenForm2->TabIndex = 3;
			this->btnOpenForm2->Text = L"ตั้งค่าเสื้อ (Form 2)";
			this->btnOpenForm2->UseVisualStyleBackColor = false;
			this->btnOpenForm2->Click += gcnew System::EventHandler(this, &AlertLogForm::btnOpenForm2_Click);

			//
			// pnlLeft
			//
			this->pnlLeft->Anchor = static_cast<System::Windows::Forms::AnchorStyles>((((System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Bottom)
				| System::Windows::Forms::AnchorStyles::Left)
				| System::Windows::Forms::AnchorStyles::Right));
			this->pnlLeft->Controls->Add(this->dgvAlerts);
			this->pnlLeft->Controls->Add(this->pnlActions);
			this->pnlLeft->Location = System::Drawing::Point(16, 48);
			this->pnlLeft->Name = L"pnlLeft";
			this->pnlLeft->Size = System::Drawing::Size(590, 584);
			this->pnlLeft->TabIndex = 1;

			//
			// dgvAlerts
			//
			this->dgvAlerts->AllowUserToAddRows = false;
			this->dgvAlerts->AllowUserToDeleteRows = false;
			this->dgvAlerts->AllowUserToResizeRows = false;
			this->dgvAlerts->Anchor = static_cast<System::Windows::Forms::AnchorStyles>((((System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Bottom)
				| System::Windows::Forms::AnchorStyles::Left)
				| System::Windows::Forms::AnchorStyles::Right));
			this->dgvAlerts->BackgroundColor = System::Drawing::Color::White;
			this->dgvAlerts->BorderStyle = System::Windows::Forms::BorderStyle::FixedSingle;
			this->dgvAlerts->CellBorderStyle = System::Windows::Forms::DataGridViewCellBorderStyle::SingleHorizontal;
			this->dgvAlerts->ColumnHeadersBorderStyle = System::Windows::Forms::DataGridViewHeaderBorderStyle::Single;

			headerStyle->Alignment = System::Windows::Forms::DataGridViewContentAlignment::MiddleCenter;
			headerStyle->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(241)), static_cast<System::Int32>(static_cast<System::Byte>(245)),
				static_cast<System::Int32>(static_cast<System::Byte>(249)));
			headerStyle->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F, System::Drawing::FontStyle::Bold));
			headerStyle->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(30)), static_cast<System::Int32>(static_cast<System::Byte>(41)),
				static_cast<System::Int32>(static_cast<System::Byte>(59)));
			headerStyle->SelectionBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(241)), static_cast<System::Int32>(static_cast<System::Byte>(245)),
				static_cast<System::Int32>(static_cast<System::Byte>(249)));
			headerStyle->SelectionForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(30)), static_cast<System::Int32>(static_cast<System::Byte>(41)),
				static_cast<System::Int32>(static_cast<System::Byte>(59)));
			this->dgvAlerts->ColumnHeadersDefaultCellStyle = headerStyle;
			this->dgvAlerts->ColumnHeadersHeight = 34;
			this->dgvAlerts->ColumnHeadersHeightSizeMode = System::Windows::Forms::DataGridViewColumnHeadersHeightSizeMode::DisableResizing;

			rowStyle->BackColor = System::Drawing::Color::White;
			rowStyle->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F));
			rowStyle->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(31)), static_cast<System::Int32>(static_cast<System::Byte>(41)),
				static_cast<System::Int32>(static_cast<System::Byte>(55)));
			rowStyle->SelectionBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(254)), static_cast<System::Int32>(static_cast<System::Byte>(226)),
				static_cast<System::Int32>(static_cast<System::Byte>(226)));
			rowStyle->SelectionForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(31)), static_cast<System::Int32>(static_cast<System::Byte>(41)),
				static_cast<System::Int32>(static_cast<System::Byte>(55)));
			this->dgvAlerts->DefaultCellStyle = rowStyle;

			altRowStyle->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(249)), static_cast<System::Int32>(static_cast<System::Byte>(250)),
				static_cast<System::Int32>(static_cast<System::Byte>(251)));
			this->dgvAlerts->AlternatingRowsDefaultCellStyle = altRowStyle;

			this->dgvAlerts->EnableHeadersVisualStyles = false;
			this->dgvAlerts->GridColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(229)), static_cast<System::Int32>(static_cast<System::Byte>(231)),
				static_cast<System::Int32>(static_cast<System::Byte>(235)));
			this->dgvAlerts->Location = System::Drawing::Point(0, 0);
			this->dgvAlerts->MultiSelect = false;
			this->dgvAlerts->Name = L"dgvAlerts";
			this->dgvAlerts->ReadOnly = true;
			this->dgvAlerts->RowHeadersVisible = false;
			this->dgvAlerts->RowTemplate->Height = 30;
			this->dgvAlerts->SelectionMode = System::Windows::Forms::DataGridViewSelectionMode::FullRowSelect;
			this->dgvAlerts->Size = System::Drawing::Size(590, 530);
			this->dgvAlerts->TabIndex = 0;

			centerStyle->Alignment = System::Windows::Forms::DataGridViewContentAlignment::MiddleCenter;

			statusStyle->Alignment = System::Windows::Forms::DataGridViewContentAlignment::MiddleCenter;
			statusStyle->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F, System::Drawing::FontStyle::Bold));
			statusStyle->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(200)), static_cast<System::Int32>(static_cast<System::Byte>(30)),
				static_cast<System::Int32>(static_cast<System::Byte>(30)));
			statusStyle->SelectionForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(185)), static_cast<System::Int32>(static_cast<System::Byte>(28)),
				static_cast<System::Int32>(static_cast<System::Byte>(28)));

			this->colIndex->DefaultCellStyle = centerStyle;
			this->colIndex->HeaderText = L"#";
			this->colIndex->Name = L"colIndex";
			this->colIndex->ReadOnly = true;
			this->colIndex->SortMode = System::Windows::Forms::DataGridViewColumnSortMode::NotSortable;
			this->colIndex->Width = 48;

			this->colTime->DefaultCellStyle = centerStyle;
			this->colTime->HeaderText = L"เวลา";
			this->colTime->Name = L"colTime";
			this->colTime->ReadOnly = true;
			this->colTime->SortMode = System::Windows::Forms::DataGridViewColumnSortMode::NotSortable;
			this->colTime->Width = 110;

			this->colPeopleInZone->DefaultCellStyle = centerStyle;
			this->colPeopleInZone->HeaderText = L"คนในโซน";
			this->colPeopleInZone->Name = L"colPeopleInZone";
			this->colPeopleInZone->ReadOnly = true;
			this->colPeopleInZone->SortMode = System::Windows::Forms::DataGridViewColumnSortMode::NotSortable;
			this->colPeopleInZone->Width = 98;

			this->colScore->DefaultCellStyle = centerStyle;
			this->colScore->HeaderText = L"คะแนน";
			this->colScore->Name = L"colScore";
			this->colScore->ReadOnly = true;
			this->colScore->SortMode = System::Windows::Forms::DataGridViewColumnSortMode::NotSortable;
			this->colScore->Width = 96;

			this->colStatus->AutoSizeMode = System::Windows::Forms::DataGridViewAutoSizeColumnMode::Fill;
			this->colStatus->DefaultCellStyle = statusStyle;
			this->colStatus->HeaderText = L"สถานะ";
			this->colStatus->Name = L"colStatus";
			this->colStatus->ReadOnly = true;
			this->colStatus->SortMode = System::Windows::Forms::DataGridViewColumnSortMode::NotSortable;

			this->dgvAlerts->Columns->AddRange(gcnew cli::array<System::Windows::Forms::DataGridViewColumn^>(5) {
				this->colIndex,
				this->colTime,
				this->colPeopleInZone,
				this->colScore,
				this->colStatus
			});
			this->dgvAlerts->SelectionChanged += gcnew System::EventHandler(this, &AlertLogForm::dgvAlerts_SelectionChanged);

			//
			// pnlActions
			//
			this->pnlActions->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(((System::Windows::Forms::AnchorStyles::Bottom | System::Windows::Forms::AnchorStyles::Left)
				| System::Windows::Forms::AnchorStyles::Right));
			this->pnlActions->Controls->Add(this->btnSimulate);
			this->pnlActions->Controls->Add(this->chkSound);
			this->pnlActions->Controls->Add(this->btnClearLog);
			this->pnlActions->Controls->Add(this->btnExportCsv);
			this->pnlActions->Location = System::Drawing::Point(0, 540);
			this->pnlActions->Name = L"pnlActions";
			this->pnlActions->Size = System::Drawing::Size(590, 44);
			this->pnlActions->TabIndex = 1;

			//
			// btnExportCsv
			//
			this->btnExportCsv->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(37)), static_cast<System::Int32>(static_cast<System::Byte>(99)),
				static_cast<System::Int32>(static_cast<System::Byte>(235)));
			this->btnExportCsv->FlatAppearance->BorderSize = 0;
			this->btnExportCsv->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnExportCsv->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.25F, System::Drawing::FontStyle::Bold));
			this->btnExportCsv->ForeColor = System::Drawing::Color::White;
			this->btnExportCsv->Location = System::Drawing::Point(0, 3);
			this->btnExportCsv->Name = L"btnExportCsv";
			this->btnExportCsv->Size = System::Drawing::Size(112, 38);
			this->btnExportCsv->TabIndex = 0;
			this->btnExportCsv->Text = L"ส่งออก CSV";
			this->btnExportCsv->UseVisualStyleBackColor = false;
			this->btnExportCsv->Click += gcnew System::EventHandler(this, &AlertLogForm::btnExportCsv_Click);

			//
			// btnClearLog
			//
			this->btnClearLog->BackColor = System::Drawing::Color::White;
			this->btnClearLog->FlatStyle = System::Windows::Forms::FlatStyle::System;
			this->btnClearLog->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.25F, System::Drawing::FontStyle::Regular));
			this->btnClearLog->Location = System::Drawing::Point(120, 3);
			this->btnClearLog->Name = L"btnClearLog";
			this->btnClearLog->Size = System::Drawing::Size(100, 38);
			this->btnClearLog->TabIndex = 1;
			this->btnClearLog->Text = L"ล้างบันทึก";
			this->btnClearLog->UseVisualStyleBackColor = true;
			this->btnClearLog->Click += gcnew System::EventHandler(this, &AlertLogForm::btnClearLog_Click);

			//
			// chkSound
			//
			this->chkSound->AutoSize = true;
			this->chkSound->Checked = true;
			this->chkSound->CheckState = System::Windows::Forms::CheckState::Checked;
			this->chkSound->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.5F, System::Drawing::FontStyle::Regular));
			this->chkSound->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(31)), static_cast<System::Int32>(static_cast<System::Byte>(41)),
				static_cast<System::Int32>(static_cast<System::Byte>(55)));
			this->chkSound->Location = System::Drawing::Point(230, 12);
			this->chkSound->Name = L"chkSound";
			this->chkSound->Size = System::Drawing::Size(100, 21);
			this->chkSound->TabIndex = 2;
			this->chkSound->Text = L"เปิดเสียงเตือน";
			this->chkSound->UseVisualStyleBackColor = true;
			this->chkSound->CheckedChanged += gcnew System::EventHandler(this, &AlertLogForm::chkSound_CheckedChanged);

			//
			// btnSimulate
			//
			this->btnSimulate->Anchor = static_cast<System::Windows::Forms::AnchorStyles>((System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Right));
			this->btnSimulate->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(220)), static_cast<System::Int32>(static_cast<System::Byte>(38)),
				static_cast<System::Int32>(static_cast<System::Byte>(38)));
			this->btnSimulate->FlatAppearance->BorderSize = 0;
			this->btnSimulate->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnSimulate->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F, System::Drawing::FontStyle::Bold));
			this->btnSimulate->ForeColor = System::Drawing::Color::White;
			this->btnSimulate->Location = System::Drawing::Point(456, 3);
			this->btnSimulate->Name = L"btnSimulate";
			this->btnSimulate->Size = System::Drawing::Size(134, 38);
			this->btnSimulate->TabIndex = 3;
			this->btnSimulate->Text = L"จำลองแจ้งเตือน";
			this->btnSimulate->UseVisualStyleBackColor = false;
			this->btnSimulate->Click += gcnew System::EventHandler(this, &AlertLogForm::btnSimulate_Click);

			//
			// pnlRight
			//
			this->pnlRight->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(((System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Bottom)
				| System::Windows::Forms::AnchorStyles::Right));
			this->pnlRight->Controls->Add(this->grpStats);
			this->pnlRight->Controls->Add(this->grpEvidence);
			this->pnlRight->Location = System::Drawing::Point(620, 48);
			this->pnlRight->Name = L"pnlRight";
			this->pnlRight->Size = System::Drawing::Size(424, 584);
			this->pnlRight->TabIndex = 2;

			//
			// grpEvidence
			//
			this->grpEvidence->Anchor = static_cast<System::Windows::Forms::AnchorStyles>((((System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Bottom)
				| System::Windows::Forms::AnchorStyles::Left)
				| System::Windows::Forms::AnchorStyles::Right));
			this->grpEvidence->Controls->Add(this->lblEvidenceInfo);
			this->grpEvidence->Controls->Add(this->picEvidence);
			this->grpEvidence->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F, System::Drawing::FontStyle::Bold));
			this->grpEvidence->Location = System::Drawing::Point(0, 0);
			this->grpEvidence->Name = L"grpEvidence";
			this->grpEvidence->Size = System::Drawing::Size(424, 328);
			this->grpEvidence->TabIndex = 0;
			this->grpEvidence->TabStop = false;
			this->grpEvidence->Text = L"ภาพหลักฐานของรายการที่เลือก";

			//
			// picEvidence
			//
			this->picEvidence->Anchor = static_cast<System::Windows::Forms::AnchorStyles>((((System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Bottom)
				| System::Windows::Forms::AnchorStyles::Left)
				| System::Windows::Forms::AnchorStyles::Right));
			this->picEvidence->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(242)), static_cast<System::Int32>(static_cast<System::Byte>(244)),
				static_cast<System::Int32>(static_cast<System::Byte>(248)));
			this->picEvidence->BorderStyle = System::Windows::Forms::BorderStyle::FixedSingle;
			this->picEvidence->Location = System::Drawing::Point(10, 24);
			this->picEvidence->Name = L"picEvidence";
			this->picEvidence->Size = System::Drawing::Size(404, 266);
			this->picEvidence->SizeMode = System::Windows::Forms::PictureBoxSizeMode::Zoom;
			this->picEvidence->TabIndex = 0;
			this->picEvidence->TabStop = false;

			//
			// lblEvidenceInfo
			//
			this->lblEvidenceInfo->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(((System::Windows::Forms::AnchorStyles::Bottom | System::Windows::Forms::AnchorStyles::Left)
				| System::Windows::Forms::AnchorStyles::Right));
			this->lblEvidenceInfo->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.5F, System::Drawing::FontStyle::Regular));
			this->lblEvidenceInfo->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(75)), static_cast<System::Int32>(static_cast<System::Byte>(85)),
				static_cast<System::Int32>(static_cast<System::Byte>(99)));
			this->lblEvidenceInfo->Location = System::Drawing::Point(10, 296);
			this->lblEvidenceInfo->Name = L"lblEvidenceInfo";
			this->lblEvidenceInfo->Size = System::Drawing::Size(404, 24);
			this->lblEvidenceInfo->TabIndex = 1;
			this->lblEvidenceInfo->Text = L"ยังไม่ได้เลือกรายการ — คลิกแถวในตารางเพื่อดูภาพหลักฐาน";
			this->lblEvidenceInfo->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;

			//
			// grpStats
			//
			this->grpStats->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(((System::Windows::Forms::AnchorStyles::Bottom | System::Windows::Forms::AnchorStyles::Left)
				| System::Windows::Forms::AnchorStyles::Right));
			this->grpStats->Controls->Add(this->picStatsChart);
			this->grpStats->Controls->Add(this->lblStatsSummary);
			this->grpStats->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F, System::Drawing::FontStyle::Bold));
			this->grpStats->Location = System::Drawing::Point(0, 338);
			this->grpStats->Name = L"grpStats";
			this->grpStats->Size = System::Drawing::Size(424, 246);
			this->grpStats->TabIndex = 1;
			this->grpStats->TabStop = false;
			this->grpStats->Text = L"สถิติและกราฟจำนวนคนในโซนตามเวลา";

			//
			// lblStatsSummary
			//
			this->lblStatsSummary->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(((System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left)
				| System::Windows::Forms::AnchorStyles::Right));
			this->lblStatsSummary->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.25F, System::Drawing::FontStyle::Bold));
			this->lblStatsSummary->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(30)), static_cast<System::Int32>(static_cast<System::Byte>(41)),
				static_cast<System::Int32>(static_cast<System::Byte>(59)));
			this->lblStatsSummary->Location = System::Drawing::Point(10, 22);
			this->lblStatsSummary->Name = L"lblStatsSummary";
			this->lblStatsSummary->Size = System::Drawing::Size(404, 24);
			this->lblStatsSummary->TabIndex = 0;
			this->lblStatsSummary->Text = L"สถิติ — แจ้งเตือนวันนี้: 0 ครั้ง • คนในโซนสูงสุด: 0";
			this->lblStatsSummary->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;

			//
			// picStatsChart
			//
			this->picStatsChart->Anchor = static_cast<System::Windows::Forms::AnchorStyles>((((System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Bottom)
				| System::Windows::Forms::AnchorStyles::Left)
				| System::Windows::Forms::AnchorStyles::Right));
			this->picStatsChart->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(252)), static_cast<System::Int32>(static_cast<System::Byte>(253)),
				static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->picStatsChart->BorderStyle = System::Windows::Forms::BorderStyle::FixedSingle;
			this->picStatsChart->Location = System::Drawing::Point(10, 50);
			this->picStatsChart->Name = L"picStatsChart";
			this->picStatsChart->Size = System::Drawing::Size(404, 184);
			this->picStatsChart->SizeMode = System::Windows::Forms::PictureBoxSizeMode::StretchImage;
			this->picStatsChart->TabIndex = 1;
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

			//
			// AlertLogForm
			//
			this->AutoScaleDimensions = System::Drawing::SizeF(7, 15);
			this->AutoScaleMode = System::Windows::Forms::AutoScaleMode::Font;
			this->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(248)), static_cast<System::Int32>(static_cast<System::Byte>(250)),
				static_cast<System::Int32>(static_cast<System::Byte>(252)));
			this->ClientSize = System::Drawing::Size(1060, 648);
			this->Controls->Add(this->btnOpenForm2);
			this->Controls->Add(this->pnlRight);
			this->Controls->Add(this->pnlLeft);
			this->Controls->Add(this->lblHeaderBanner);
			this->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F));
			this->MinimumSize = System::Drawing::Size(960, 600);
			this->Name = L"AlertLogForm";
			this->StartPosition = System::Windows::Forms::FormStartPosition::CenterScreen;
			this->Text = L"Alert Log & Statistics";
			this->FormClosing += gcnew System::Windows::Forms::FormClosingEventHandler(this, &AlertLogForm::AlertLogForm_FormClosing);
			this->Load += gcnew System::EventHandler(this, &AlertLogForm::AlertLogForm_Load);

			this->pnlLeft->ResumeLayout(false);
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->dgvAlerts))->EndInit();
			this->pnlActions->ResumeLayout(false);
			this->pnlActions->PerformLayout();
			this->pnlRight->ResumeLayout(false);
			this->grpEvidence->ResumeLayout(false);
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->picEvidence))->EndInit();
			this->grpStats->ResumeLayout(false);
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->picStatsChart))->EndInit();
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
