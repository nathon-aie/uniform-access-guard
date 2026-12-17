#pragma once

// Forward declaration keeps OpenCV headers out of the Form header
// so Visual Studio 2026 Windows Forms Designer can load this file cleanly.
#include "UiTheme.h"

struct UniformSetupNative;

namespace UniformAccessGuard {

	using namespace System;
	using namespace System::ComponentModel;
	using namespace System::Collections;
	using namespace System::Windows::Forms;
	using namespace System::Data;
	using namespace System::Drawing;

	/// <summary>
	/// Form 2: Uniform Setup - Reference shirt ROI selection, H-S Histogram analysis, and threshold tuning.
	/// </summary>
	public ref class UniformSetupForm : public System::Windows::Forms::Form
	{
	public:
		UniformSetupForm(void)
		{
			InitializeComponent();
			UiTheme::Attach(this);
			m_native = nullptr;
			m_isDragging = false;
			m_cameraActive = false;
			m_hasTestScore = false;
			m_lastTestScore = 0.0;
		}

	protected:
		~UniformSetupForm()
		{
			this->!UniformSetupForm();
			if (components)
			{
				delete components;
			}
		}

		!UniformSetupForm()
		{
			ReleaseNativeState();
		}

	private:
		UniformSetupNative* m_native;
		bool m_isDragging;
		bool m_cameraActive;
		bool m_hasTestScore;
		double m_lastTestScore;
		System::Drawing::Point m_dragStartClient;
		System::Drawing::Point m_dragCurrentClient;

	private: System::Windows::Forms::Panel^ pnlHeader;
	private: System::Windows::Forms::Label^ lblLogo;
	private: System::Windows::Forms::Label^ lblBrand;
	private: System::Windows::Forms::Label^ lblPageTitle;
	private: System::Windows::Forms::Panel^ pnlHeaderRule;
	private: System::Windows::Forms::Label^ lblSteps;
	private: System::Windows::Forms::Panel^ pnlRight;
	private: System::Windows::Forms::Panel^ grpSource;
	private: System::Windows::Forms::Label^ grpSourceEyebrow;
	private: System::Windows::Forms::Label^ grpSourceTitle;
	private: System::Windows::Forms::Button^ btnLoadImage;
	private: System::Windows::Forms::Button^ btnCamera;
	private: System::Windows::Forms::Panel^ grpHistogram;
	private: System::Windows::Forms::Label^ grpHistogramEyebrow;
	private: System::Windows::Forms::Label^ grpHistogramTitle;
	private: System::Windows::Forms::PictureBox^ picHistogram;
	private: System::Windows::Forms::Panel^ pnlMeanColor;
	private: System::Windows::Forms::Label^ lblMeanColorTitle;
	private: System::Windows::Forms::Label^ lblMeanColorInfo;
	private: System::Windows::Forms::Panel^ grpTest;
	private: System::Windows::Forms::Label^ grpTestEyebrow;
	private: System::Windows::Forms::Label^ grpTestTitle;
	private: System::Windows::Forms::Label^ lblThreshold;
	private: System::Windows::Forms::TrackBar^ trkThreshold;
	private: System::Windows::Forms::Button^ btnTestImage;
	private: System::Windows::Forms::Button^ btnBackToRef;
	private: System::Windows::Forms::Label^ lblTestResult;
	private: System::Windows::Forms::Button^ btnSaveRef;
	private: System::Windows::Forms::Panel^ pnlStage;
	private: System::Windows::Forms::Panel^ pnlStageCard;
	private: System::Windows::Forms::PictureBox^ picSample;
	private: System::Windows::Forms::Label^ lblRoiStatus;
	private: System::Windows::Forms::Panel^ pnlFeatures;
	private: System::Windows::Forms::Label^ lblFeatEyebrow;
	private: System::Windows::Forms::Label^ lblFeatTitle;
	private: System::Windows::Forms::Label^ lblFeatSummary;
	private: System::Windows::Forms::CheckBox^ chkRequireLogo;
	private: System::Windows::Forms::CheckBox^ chkRequirePattern;
	private: System::Windows::Forms::Panel^ pnlBannerGap;
	private: System::Windows::Forms::Label^ lblModeBanner;
	private: System::Windows::Forms::Timer^ tmrCamera;
	private: System::Windows::Forms::OpenFileDialog^ openImageDialog;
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
			this->lblSteps = (gcnew System::Windows::Forms::Label());
			this->pnlRight = (gcnew System::Windows::Forms::Panel());
			this->grpSource = (gcnew System::Windows::Forms::Panel());
			this->grpSourceEyebrow = (gcnew System::Windows::Forms::Label());
			this->grpSourceTitle = (gcnew System::Windows::Forms::Label());
			this->btnLoadImage = (gcnew System::Windows::Forms::Button());
			this->btnCamera = (gcnew System::Windows::Forms::Button());
			this->grpHistogram = (gcnew System::Windows::Forms::Panel());
			this->grpHistogramEyebrow = (gcnew System::Windows::Forms::Label());
			this->grpHistogramTitle = (gcnew System::Windows::Forms::Label());
			this->picHistogram = (gcnew System::Windows::Forms::PictureBox());
			this->pnlMeanColor = (gcnew System::Windows::Forms::Panel());
			this->lblMeanColorTitle = (gcnew System::Windows::Forms::Label());
			this->lblMeanColorInfo = (gcnew System::Windows::Forms::Label());
			this->grpTest = (gcnew System::Windows::Forms::Panel());
			this->grpTestEyebrow = (gcnew System::Windows::Forms::Label());
			this->grpTestTitle = (gcnew System::Windows::Forms::Label());
			this->lblThreshold = (gcnew System::Windows::Forms::Label());
			this->trkThreshold = (gcnew System::Windows::Forms::TrackBar());
			this->btnTestImage = (gcnew System::Windows::Forms::Button());
			this->btnBackToRef = (gcnew System::Windows::Forms::Button());
			this->lblTestResult = (gcnew System::Windows::Forms::Label());
			this->btnSaveRef = (gcnew System::Windows::Forms::Button());
			this->pnlStage = (gcnew System::Windows::Forms::Panel());
			this->pnlStageCard = (gcnew System::Windows::Forms::Panel());
			this->picSample = (gcnew System::Windows::Forms::PictureBox());
			this->lblRoiStatus = (gcnew System::Windows::Forms::Label());
			this->pnlFeatures = (gcnew System::Windows::Forms::Panel());
			this->lblFeatEyebrow = (gcnew System::Windows::Forms::Label());
			this->lblFeatTitle = (gcnew System::Windows::Forms::Label());
			this->lblFeatSummary = (gcnew System::Windows::Forms::Label());
			this->chkRequireLogo = (gcnew System::Windows::Forms::CheckBox());
			this->chkRequirePattern = (gcnew System::Windows::Forms::CheckBox());
			this->pnlBannerGap = (gcnew System::Windows::Forms::Panel());
			this->lblModeBanner = (gcnew System::Windows::Forms::Label());
			this->tmrCamera = (gcnew System::Windows::Forms::Timer(this->components));
			this->openImageDialog = (gcnew System::Windows::Forms::OpenFileDialog());
			this->pnlHeader->SuspendLayout();
			this->pnlRight->SuspendLayout();
			this->grpSource->SuspendLayout();
			this->grpHistogram->SuspendLayout();
			this->grpTest->SuspendLayout();
			this->pnlStage->SuspendLayout();
			this->pnlStageCard->SuspendLayout();
			this->pnlFeatures->SuspendLayout();
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->picHistogram))->BeginInit();
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->trkThreshold))->BeginInit();
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->picSample))->BeginInit();
			this->SuspendLayout();
			// 
			// pnlHeader
			// 
			this->pnlHeader->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->pnlHeader->Location = System::Drawing::Point(0, 0);
			this->pnlHeader->Name = L"pnlHeader";
			this->pnlHeader->Size = System::Drawing::Size(1160, 64);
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
			this->lblPageTitle->Text = L"ตั้งค่าเสื้ออ้างอิง  ·  Uniform Setup";
			this->lblPageTitle->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// pnlHeaderRule
			// 
			this->pnlHeaderRule->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->pnlHeaderRule->Location = System::Drawing::Point(0, 64);
			this->pnlHeaderRule->Name = L"pnlHeaderRule";
			this->pnlHeaderRule->Size = System::Drawing::Size(1160, 2);
			this->pnlHeaderRule->TabIndex = 4;
			this->pnlHeaderRule->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->pnlHeaderRule->Dock = System::Windows::Forms::DockStyle::Top;
			// 
			// lblSteps
			// 
			this->lblSteps->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Right);
			this->lblSteps->Location = System::Drawing::Point(680, 22);
			this->lblSteps->Name = L"lblSteps";
			this->lblSteps->Size = System::Drawing::Size(460, 22);
			this->lblSteps->TabIndex = 5;
			this->lblSteps->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->lblSteps->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F, System::Drawing::FontStyle::Regular));
			this->lblSteps->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(168)), static_cast<System::Int32>(static_cast<System::Byte>(162)), static_cast<System::Int32>(static_cast<System::Byte>(158)));
			this->lblSteps->Text = L"โหลดภาพ  →  ลาก ROI บนเสื้อ  →  ทดสอบ  →  บันทึก";
			this->lblSteps->TextAlign = System::Drawing::ContentAlignment::MiddleRight;
			// 
			// pnlRight
			// 
			this->pnlRight->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->pnlRight->Location = System::Drawing::Point(740, 66);
			this->pnlRight->Name = L"pnlRight";
			this->pnlRight->Size = System::Drawing::Size(420, 764);
			this->pnlRight->TabIndex = 6;
			this->pnlRight->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->pnlRight->Dock = System::Windows::Forms::DockStyle::Right;
			this->pnlRight->AutoScroll = true;
			// 
			// grpSource
			// 
			this->grpSource->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->grpSource->Location = System::Drawing::Point(20, 20);
			this->grpSource->Name = L"grpSource";
			this->grpSource->Size = System::Drawing::Size(380, 112);
			this->grpSource->TabIndex = 7;
			this->grpSource->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->grpSource->Tag = L"card";
			// 
			// grpSourceEyebrow
			// 
			this->grpSourceEyebrow->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->grpSourceEyebrow->Location = System::Drawing::Point(18, 14);
			this->grpSourceEyebrow->Name = L"grpSourceEyebrow";
			this->grpSourceEyebrow->Size = System::Drawing::Size(344, 16);
			this->grpSourceEyebrow->TabIndex = 8;
			this->grpSourceEyebrow->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->grpSourceEyebrow->Font = (gcnew System::Drawing::Font(L"Segoe UI", 7.5F, System::Drawing::FontStyle::Bold));
			this->grpSourceEyebrow->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->grpSourceEyebrow->Text = L"01  ·  SOURCE";
			this->grpSourceEyebrow->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// grpSourceTitle
			// 
			this->grpSourceTitle->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->grpSourceTitle->Location = System::Drawing::Point(18, 30);
			this->grpSourceTitle->Name = L"grpSourceTitle";
			this->grpSourceTitle->Size = System::Drawing::Size(344, 24);
			this->grpSourceTitle->TabIndex = 9;
			this->grpSourceTitle->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->grpSourceTitle->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 11.0F, System::Drawing::FontStyle::Regular));
			this->grpSourceTitle->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->grpSourceTitle->Text = L"แหล่งภาพเสื้อตัวอย่าง";
			this->grpSourceTitle->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// btnLoadImage
			// 
			this->btnLoadImage->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->btnLoadImage->Location = System::Drawing::Point(18, 62);
			this->btnLoadImage->Name = L"btnLoadImage";
			this->btnLoadImage->Size = System::Drawing::Size(168, 38);
			this->btnLoadImage->TabIndex = 10;
			this->btnLoadImage->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->btnLoadImage->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnLoadImage->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(214)), static_cast<System::Int32>(static_cast<System::Byte>(211)), static_cast<System::Int32>(static_cast<System::Byte>(209)));
			this->btnLoadImage->FlatAppearance->BorderSize = 1;
			this->btnLoadImage->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnLoadImage->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnLoadImage->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnLoadImage->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.5F, System::Drawing::FontStyle::Regular));
			this->btnLoadImage->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->btnLoadImage->Text = L"โหลดภาพ";
			this->btnLoadImage->UseVisualStyleBackColor = false;
			this->btnLoadImage->Click += gcnew System::EventHandler(this, &UniformSetupForm::btnLoadImage_Click);
			// 
			// btnCamera
			// 
			this->btnCamera->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->btnCamera->Location = System::Drawing::Point(194, 62);
			this->btnCamera->Name = L"btnCamera";
			this->btnCamera->Size = System::Drawing::Size(168, 38);
			this->btnCamera->TabIndex = 11;
			this->btnCamera->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->btnCamera->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnCamera->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(214)), static_cast<System::Int32>(static_cast<System::Byte>(211)), static_cast<System::Int32>(static_cast<System::Byte>(209)));
			this->btnCamera->FlatAppearance->BorderSize = 1;
			this->btnCamera->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnCamera->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnCamera->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnCamera->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.5F, System::Drawing::FontStyle::Regular));
			this->btnCamera->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->btnCamera->Text = L"เปิดกล้อง";
			this->btnCamera->UseVisualStyleBackColor = false;
			this->btnCamera->Click += gcnew System::EventHandler(this, &UniformSetupForm::btnCamera_Click);
			// 
			// grpHistogram
			// 
			this->grpHistogram->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->grpHistogram->Location = System::Drawing::Point(20, 144);
			this->grpHistogram->Name = L"grpHistogram";
			this->grpHistogram->Size = System::Drawing::Size(380, 306);
			this->grpHistogram->TabIndex = 12;
			this->grpHistogram->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->grpHistogram->Tag = L"card";
			// 
			// grpHistogramEyebrow
			// 
			this->grpHistogramEyebrow->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->grpHistogramEyebrow->Location = System::Drawing::Point(18, 14);
			this->grpHistogramEyebrow->Name = L"grpHistogramEyebrow";
			this->grpHistogramEyebrow->Size = System::Drawing::Size(344, 16);
			this->grpHistogramEyebrow->TabIndex = 13;
			this->grpHistogramEyebrow->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->grpHistogramEyebrow->Font = (gcnew System::Drawing::Font(L"Segoe UI", 7.5F, System::Drawing::FontStyle::Bold));
			this->grpHistogramEyebrow->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->grpHistogramEyebrow->Text = L"02  ·  COLOR PROFILE";
			this->grpHistogramEyebrow->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// grpHistogramTitle
			// 
			this->grpHistogramTitle->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->grpHistogramTitle->Location = System::Drawing::Point(18, 30);
			this->grpHistogramTitle->Name = L"grpHistogramTitle";
			this->grpHistogramTitle->Size = System::Drawing::Size(344, 24);
			this->grpHistogramTitle->TabIndex = 14;
			this->grpHistogramTitle->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->grpHistogramTitle->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 11.0F, System::Drawing::FontStyle::Regular));
			this->grpHistogramTitle->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->grpHistogramTitle->Text = L"ฮิสโตแกรมสี H-S ของ ROI";
			this->grpHistogramTitle->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// picHistogram
			// 
			this->picHistogram->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->picHistogram->Location = System::Drawing::Point(18, 62);
			this->picHistogram->Name = L"picHistogram";
			this->picHistogram->Size = System::Drawing::Size(344, 180);
			this->picHistogram->TabIndex = 15;
			this->picHistogram->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->picHistogram->SizeMode = System::Windows::Forms::PictureBoxSizeMode::StretchImage;
			this->picHistogram->TabStop = false;
			// 
			// pnlMeanColor
			// 
			this->pnlMeanColor->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->pnlMeanColor->Location = System::Drawing::Point(18, 252);
			this->pnlMeanColor->Name = L"pnlMeanColor";
			this->pnlMeanColor->Size = System::Drawing::Size(40, 40);
			this->pnlMeanColor->TabIndex = 16;
			this->pnlMeanColor->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(210)), static_cast<System::Int32>(static_cast<System::Byte>(214)), static_cast<System::Int32>(static_cast<System::Byte>(220)));
			// 
			// lblMeanColorTitle
			// 
			this->lblMeanColorTitle->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblMeanColorTitle->Location = System::Drawing::Point(68, 252);
			this->lblMeanColorTitle->Name = L"lblMeanColorTitle";
			this->lblMeanColorTitle->Size = System::Drawing::Size(294, 18);
			this->lblMeanColorTitle->TabIndex = 17;
			this->lblMeanColorTitle->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->lblMeanColorTitle->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.0F, System::Drawing::FontStyle::Regular));
			this->lblMeanColorTitle->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->lblMeanColorTitle->Text = L"สีเฉลี่ย";
			this->lblMeanColorTitle->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// lblMeanColorInfo
			// 
			this->lblMeanColorInfo->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblMeanColorInfo->Location = System::Drawing::Point(68, 270);
			this->lblMeanColorInfo->Name = L"lblMeanColorInfo";
			this->lblMeanColorInfo->Size = System::Drawing::Size(294, 22);
			this->lblMeanColorInfo->TabIndex = 18;
			this->lblMeanColorInfo->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->lblMeanColorInfo->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.5F, System::Drawing::FontStyle::Regular));
			this->lblMeanColorInfo->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			this->lblMeanColorInfo->Text = L"RGB: --, --, --  |  HSV: --, --, --";
			this->lblMeanColorInfo->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// grpTest
			// 
			this->grpTest->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->grpTest->Location = System::Drawing::Point(20, 462);
			this->grpTest->Name = L"grpTest";
			this->grpTest->Size = System::Drawing::Size(380, 218);
			this->grpTest->TabIndex = 19;
			this->grpTest->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->grpTest->Tag = L"card";
			// 
			// grpTestEyebrow
			// 
			this->grpTestEyebrow->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->grpTestEyebrow->Location = System::Drawing::Point(18, 14);
			this->grpTestEyebrow->Name = L"grpTestEyebrow";
			this->grpTestEyebrow->Size = System::Drawing::Size(344, 16);
			this->grpTestEyebrow->TabIndex = 20;
			this->grpTestEyebrow->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->grpTestEyebrow->Font = (gcnew System::Drawing::Font(L"Segoe UI", 7.5F, System::Drawing::FontStyle::Bold));
			this->grpTestEyebrow->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->grpTestEyebrow->Text = L"03  ·  VALIDATE";
			this->grpTestEyebrow->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// grpTestTitle
			// 
			this->grpTestTitle->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->grpTestTitle->Location = System::Drawing::Point(18, 30);
			this->grpTestTitle->Name = L"grpTestTitle";
			this->grpTestTitle->Size = System::Drawing::Size(344, 24);
			this->grpTestTitle->TabIndex = 21;
			this->grpTestTitle->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->grpTestTitle->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 11.0F, System::Drawing::FontStyle::Regular));
			this->grpTestTitle->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->grpTestTitle->Text = L"เกณฑ์ความเหมือนและการทดสอบ";
			this->grpTestTitle->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// lblThreshold
			// 
			this->lblThreshold->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblThreshold->Location = System::Drawing::Point(18, 60);
			this->lblThreshold->Name = L"lblThreshold";
			this->lblThreshold->Size = System::Drawing::Size(344, 20);
			this->lblThreshold->TabIndex = 22;
			this->lblThreshold->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->lblThreshold->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.5F, System::Drawing::FontStyle::Regular));
			this->lblThreshold->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->lblThreshold->Text = L"Threshold: 0.60";
			this->lblThreshold->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// trkThreshold
			// 
			this->trkThreshold->Location = System::Drawing::Point(12, 82);
			this->trkThreshold->Name = L"trkThreshold";
			this->trkThreshold->Size = System::Drawing::Size(356, 45);
			this->trkThreshold->TabIndex = 23;
			this->trkThreshold->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->trkThreshold->Maximum = 100;
			this->trkThreshold->TickFrequency = 10;
			this->trkThreshold->Value = 60;
			this->trkThreshold->Scroll += gcnew System::EventHandler(this, &UniformSetupForm::trkThreshold_Scroll);
			// 
			// btnTestImage
			// 
			this->btnTestImage->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->btnTestImage->Location = System::Drawing::Point(18, 130);
			this->btnTestImage->Name = L"btnTestImage";
			this->btnTestImage->Size = System::Drawing::Size(232, 36);
			this->btnTestImage->TabIndex = 24;
			this->btnTestImage->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->btnTestImage->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnTestImage->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(214)), static_cast<System::Int32>(static_cast<System::Byte>(211)), static_cast<System::Int32>(static_cast<System::Byte>(209)));
			this->btnTestImage->FlatAppearance->BorderSize = 1;
			this->btnTestImage->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnTestImage->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnTestImage->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnTestImage->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.5F, System::Drawing::FontStyle::Regular));
			this->btnTestImage->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->btnTestImage->Text = L"ทดสอบกับภาพอื่น…";
			this->btnTestImage->UseVisualStyleBackColor = false;
			this->btnTestImage->Click += gcnew System::EventHandler(this, &UniformSetupForm::btnTestImage_Click);
			// 
			// btnBackToRef
			// 
			this->btnBackToRef->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->btnBackToRef->Location = System::Drawing::Point(258, 130);
			this->btnBackToRef->Name = L"btnBackToRef";
			this->btnBackToRef->Size = System::Drawing::Size(104, 36);
			this->btnBackToRef->TabIndex = 25;
			this->btnBackToRef->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->btnBackToRef->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnBackToRef->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(214)), static_cast<System::Int32>(static_cast<System::Byte>(211)), static_cast<System::Int32>(static_cast<System::Byte>(209)));
			this->btnBackToRef->FlatAppearance->BorderSize = 1;
			this->btnBackToRef->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnBackToRef->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->btnBackToRef->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnBackToRef->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.5F, System::Drawing::FontStyle::Regular));
			this->btnBackToRef->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->btnBackToRef->Text = L"ภาพอ้างอิง";
			this->btnBackToRef->UseVisualStyleBackColor = false;
			this->btnBackToRef->Enabled = false;
			this->btnBackToRef->Click += gcnew System::EventHandler(this, &UniformSetupForm::btnBackToRef_Click);
			// 
			// lblTestResult
			// 
			this->lblTestResult->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblTestResult->Location = System::Drawing::Point(18, 174);
			this->lblTestResult->Name = L"lblTestResult";
			this->lblTestResult->Size = System::Drawing::Size(344, 32);
			this->lblTestResult->TabIndex = 26;
			this->lblTestResult->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->lblTestResult->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.0F, System::Drawing::FontStyle::Regular));
			this->lblTestResult->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			this->lblTestResult->Text = L"คะแนน: --  (เลือก ROI ก่อน แล้วกดทดสอบ)";
			this->lblTestResult->TextAlign = System::Drawing::ContentAlignment::MiddleCenter;
			// 
			// btnSaveRef
			// 
			this->btnSaveRef->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->btnSaveRef->Location = System::Drawing::Point(20, 692);
			this->btnSaveRef->Name = L"btnSaveRef";
			this->btnSaveRef->Size = System::Drawing::Size(380, 46);
			this->btnSaveRef->TabIndex = 27;
			this->btnSaveRef->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->btnSaveRef->Cursor = System::Windows::Forms::Cursors::Hand;
			this->btnSaveRef->FlatAppearance->BorderColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->btnSaveRef->FlatAppearance->BorderSize = 1;
			this->btnSaveRef->FlatAppearance->MouseDownBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(133)), static_cast<System::Int32>(static_cast<System::Byte>(77)), static_cast<System::Int32>(static_cast<System::Byte>(14)));
			this->btnSaveRef->FlatAppearance->MouseOverBackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(133)), static_cast<System::Int32>(static_cast<System::Byte>(77)), static_cast<System::Int32>(static_cast<System::Byte>(14)));
			this->btnSaveRef->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnSaveRef->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 10.5F, System::Drawing::FontStyle::Regular));
			this->btnSaveRef->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->btnSaveRef->Text = L"บันทึกเป็นเสื้ออ้างอิง";
			this->btnSaveRef->UseVisualStyleBackColor = false;
			this->btnSaveRef->Click += gcnew System::EventHandler(this, &UniformSetupForm::btnSaveRef_Click);
			// 
			// pnlStage
			// 
			this->pnlStage->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->pnlStage->Location = System::Drawing::Point(0, 66);
			this->pnlStage->Name = L"pnlStage";
			this->pnlStage->Size = System::Drawing::Size(740, 764);
			this->pnlStage->TabIndex = 28;
			this->pnlStage->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->pnlStage->Dock = System::Windows::Forms::DockStyle::Fill;
			this->pnlStage->Padding = System::Windows::Forms::Padding(20, 20, 0, 20);
			// 
			// pnlStageCard
			// 
			this->pnlStageCard->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->pnlStageCard->Location = System::Drawing::Point(20, 20);
			this->pnlStageCard->Name = L"pnlStageCard";
			this->pnlStageCard->Size = System::Drawing::Size(720, 724);
			this->pnlStageCard->TabIndex = 29;
			this->pnlStageCard->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->pnlStageCard->Tag = L"card";
			this->pnlStageCard->Dock = System::Windows::Forms::DockStyle::Fill;
			this->pnlStageCard->Padding = System::Windows::Forms::Padding(16, 16, 16, 8);
			// 
			// picSample
			// 
			this->picSample->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->picSample->Location = System::Drawing::Point(16, 66);
			this->picSample->Name = L"picSample";
			this->picSample->Size = System::Drawing::Size(688, 610);
			this->picSample->TabIndex = 30;
			this->picSample->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->picSample->Cursor = System::Windows::Forms::Cursors::Cross;
			this->picSample->Dock = System::Windows::Forms::DockStyle::Fill;
			this->picSample->SizeMode = System::Windows::Forms::PictureBoxSizeMode::Zoom;
			this->picSample->TabStop = false;
			this->picSample->Paint += gcnew System::Windows::Forms::PaintEventHandler(this, &UniformSetupForm::picSample_Paint);
			this->picSample->MouseDown += gcnew System::Windows::Forms::MouseEventHandler(this, &UniformSetupForm::picSample_MouseDown);
			this->picSample->MouseMove += gcnew System::Windows::Forms::MouseEventHandler(this, &UniformSetupForm::picSample_MouseMove);
			this->picSample->MouseUp += gcnew System::Windows::Forms::MouseEventHandler(this, &UniformSetupForm::picSample_MouseUp);
			this->picSample->Resize += gcnew System::EventHandler(this, &UniformSetupForm::picSample_Resize);
			// 
			// lblRoiStatus
			// 
			this->lblRoiStatus->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblRoiStatus->Location = System::Drawing::Point(16, 670);
			this->lblRoiStatus->Name = L"lblRoiStatus";
			this->lblRoiStatus->Size = System::Drawing::Size(688, 40);
			this->lblRoiStatus->TabIndex = 31;
			this->lblRoiStatus->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->lblRoiStatus->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.75F, System::Drawing::FontStyle::Regular));
			this->lblRoiStatus->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			this->lblRoiStatus->Text = L"ยังไม่มีภาพ — กด โหลดภาพ หรือ เปิดกล้อง เพื่อเริ่มต้น";
			this->lblRoiStatus->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			this->lblRoiStatus->Dock = System::Windows::Forms::DockStyle::Bottom;
			// 
			// pnlFeatures
			// 
			this->pnlFeatures->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->pnlFeatures->Location = System::Drawing::Point(16, 570);
			this->pnlFeatures->Name = L"pnlFeatures";
			this->pnlFeatures->Size = System::Drawing::Size(688, 96);
			this->pnlFeatures->TabIndex = 32;
			this->pnlFeatures->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->pnlFeatures->Tag = L"soft";
			this->pnlFeatures->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->pnlFeatures->Dock = System::Windows::Forms::DockStyle::Bottom;
			// 
			// lblFeatEyebrow
			// 
			this->lblFeatEyebrow->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblFeatEyebrow->Location = System::Drawing::Point(16, 10);
			this->lblFeatEyebrow->Name = L"lblFeatEyebrow";
			this->lblFeatEyebrow->Size = System::Drawing::Size(320, 16);
			this->lblFeatEyebrow->TabIndex = 33;
			this->lblFeatEyebrow->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->lblFeatEyebrow->Font = (gcnew System::Drawing::Font(L"Segoe UI", 7.5F, System::Drawing::FontStyle::Bold));
			this->lblFeatEyebrow->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(161)), static_cast<System::Int32>(static_cast<System::Byte>(98)), static_cast<System::Int32>(static_cast<System::Byte>(7)));
			this->lblFeatEyebrow->Text = L"04  ·  FEATURES";
			this->lblFeatEyebrow->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// lblFeatTitle
			// 
			this->lblFeatTitle->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblFeatTitle->Location = System::Drawing::Point(16, 26);
			this->lblFeatTitle->Name = L"lblFeatTitle";
			this->lblFeatTitle->Size = System::Drawing::Size(340, 22);
			this->lblFeatTitle->TabIndex = 34;
			this->lblFeatTitle->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->lblFeatTitle->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 10.5F, System::Drawing::FontStyle::Regular));
			this->lblFeatTitle->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->lblFeatTitle->Text = L"จุดเด่นบนเสื้อ: ตรา / ข้อความ / ลวดลาย";
			this->lblFeatTitle->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// lblFeatSummary
			// 
			this->lblFeatSummary->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left | System::Windows::Forms::AnchorStyles::Right);
			this->lblFeatSummary->Location = System::Drawing::Point(16, 50);
			this->lblFeatSummary->Name = L"lblFeatSummary";
			this->lblFeatSummary->Size = System::Drawing::Size(328, 38);
			this->lblFeatSummary->TabIndex = 35;
			this->lblFeatSummary->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->lblFeatSummary->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.5F, System::Drawing::FontStyle::Regular));
			this->lblFeatSummary->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(87)), static_cast<System::Int32>(static_cast<System::Byte>(83)), static_cast<System::Int32>(static_cast<System::Byte>(78)));
			this->lblFeatSummary->Text = L"ลาก ROI บนเสื้อเพื่อจับจุดเด่น (ครอบตรา/ข้อความด้วยจะดีที่สุด)";
			this->lblFeatSummary->TextAlign = System::Drawing::ContentAlignment::TopLeft;
			// 
			// chkRequireLogo
			// 
			this->chkRequireLogo->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Right);
			this->chkRequireLogo->Location = System::Drawing::Point(358, 18);
			this->chkRequireLogo->Name = L"chkRequireLogo";
			this->chkRequireLogo->Size = System::Drawing::Size(314, 26);
			this->chkRequireLogo->TabIndex = 36;
			this->chkRequireLogo->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->chkRequireLogo->Checked = true;
			this->chkRequireLogo->CheckState = System::Windows::Forms::CheckState::Checked;
			this->chkRequireLogo->Cursor = System::Windows::Forms::Cursors::Hand;
			this->chkRequireLogo->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.5F, System::Drawing::FontStyle::Regular));
			this->chkRequireLogo->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->chkRequireLogo->Text = L"ต้องพบตรา/ข้อความเดียวกัน";
			this->chkRequireLogo->CheckedChanged += gcnew System::EventHandler(this, &UniformSetupForm::chkRequireLogo_CheckedChanged);
			// 
			// chkRequirePattern
			// 
			this->chkRequirePattern->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Right);
			this->chkRequirePattern->Location = System::Drawing::Point(358, 52);
			this->chkRequirePattern->Name = L"chkRequirePattern";
			this->chkRequirePattern->Size = System::Drawing::Size(314, 26);
			this->chkRequirePattern->TabIndex = 37;
			this->chkRequirePattern->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(245)), static_cast<System::Int32>(static_cast<System::Byte>(244)));
			this->chkRequirePattern->Checked = false;
			this->chkRequirePattern->Cursor = System::Windows::Forms::Cursors::Hand;
			this->chkRequirePattern->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.5F, System::Drawing::FontStyle::Regular));
			this->chkRequirePattern->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(28)), static_cast<System::Int32>(static_cast<System::Byte>(25)), static_cast<System::Int32>(static_cast<System::Byte>(23)));
			this->chkRequirePattern->Text = L"ต้องมีลวดลายผ้าเหมือนกัน";
			this->chkRequirePattern->CheckedChanged += gcnew System::EventHandler(this, &UniformSetupForm::chkRequirePattern_CheckedChanged);
			// 
			// pnlBannerGap
			// 
			this->pnlBannerGap->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->pnlBannerGap->Location = System::Drawing::Point(16, 50);
			this->pnlBannerGap->Name = L"pnlBannerGap";
			this->pnlBannerGap->Size = System::Drawing::Size(688, 12);
			this->pnlBannerGap->TabIndex = 38;
			this->pnlBannerGap->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)), static_cast<System::Int32>(static_cast<System::Byte>(255)));
			this->pnlBannerGap->Dock = System::Windows::Forms::DockStyle::Top;
			// 
			// lblModeBanner
			// 
			this->lblModeBanner->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left);
			this->lblModeBanner->Location = System::Drawing::Point(16, 16);
			this->lblModeBanner->Name = L"lblModeBanner";
			this->lblModeBanner->Size = System::Drawing::Size(688, 34);
			this->lblModeBanner->TabIndex = 39;
			this->lblModeBanner->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(254)), static_cast<System::Int32>(static_cast<System::Byte>(252)), static_cast<System::Int32>(static_cast<System::Byte>(232)));
			this->lblModeBanner->Font = (gcnew System::Drawing::Font(L"Segoe UI Semibold", 9.0F, System::Drawing::FontStyle::Regular));
			this->lblModeBanner->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(133)), static_cast<System::Int32>(static_cast<System::Byte>(77)), static_cast<System::Int32>(static_cast<System::Byte>(14)));
			this->lblModeBanner->Text = L"  โหมด: เสื้ออ้างอิง — โหลดภาพหรือเปิดกล้อง แล้วลาก ROI บนเสื้อ";
			this->lblModeBanner->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			this->lblModeBanner->Dock = System::Windows::Forms::DockStyle::Top;
			// 
			// tmrCamera
			// 
			this->tmrCamera->Interval = 33;
			this->tmrCamera->Tick += gcnew System::EventHandler(this, &UniformSetupForm::tmrCamera_Tick);
			// 
			// openImageDialog
			// 
			this->openImageDialog->Filter = L"Image Files|*.jpg;*.jpeg;*.png;*.bmp;*.webp|All Files|*.*";
			this->openImageDialog->RestoreDirectory = true;
			this->openImageDialog->Title = L"เลือกภาพเสื้อตัวอย่าง";
			this->pnlHeader->Controls->Add(this->lblLogo);
			this->pnlHeader->Controls->Add(this->lblBrand);
			this->pnlHeader->Controls->Add(this->lblPageTitle);
			this->pnlHeader->Controls->Add(this->lblSteps);
			this->pnlRight->Controls->Add(this->grpSource);
			this->pnlRight->Controls->Add(this->grpHistogram);
			this->pnlRight->Controls->Add(this->grpTest);
			this->pnlRight->Controls->Add(this->btnSaveRef);
			this->grpSource->Controls->Add(this->grpSourceEyebrow);
			this->grpSource->Controls->Add(this->grpSourceTitle);
			this->grpSource->Controls->Add(this->btnLoadImage);
			this->grpSource->Controls->Add(this->btnCamera);
			this->grpHistogram->Controls->Add(this->grpHistogramEyebrow);
			this->grpHistogram->Controls->Add(this->grpHistogramTitle);
			this->grpHistogram->Controls->Add(this->picHistogram);
			this->grpHistogram->Controls->Add(this->pnlMeanColor);
			this->grpHistogram->Controls->Add(this->lblMeanColorTitle);
			this->grpHistogram->Controls->Add(this->lblMeanColorInfo);
			this->grpTest->Controls->Add(this->grpTestEyebrow);
			this->grpTest->Controls->Add(this->grpTestTitle);
			this->grpTest->Controls->Add(this->lblThreshold);
			this->grpTest->Controls->Add(this->trkThreshold);
			this->grpTest->Controls->Add(this->btnTestImage);
			this->grpTest->Controls->Add(this->btnBackToRef);
			this->grpTest->Controls->Add(this->lblTestResult);
			this->pnlStage->Controls->Add(this->pnlStageCard);
			this->pnlStageCard->Controls->Add(this->picSample);
			this->pnlStageCard->Controls->Add(this->lblRoiStatus);
			this->pnlStageCard->Controls->Add(this->pnlFeatures);
			this->pnlStageCard->Controls->Add(this->pnlBannerGap);
			this->pnlStageCard->Controls->Add(this->lblModeBanner);
			this->pnlFeatures->Controls->Add(this->lblFeatEyebrow);
			this->pnlFeatures->Controls->Add(this->lblFeatTitle);
			this->pnlFeatures->Controls->Add(this->lblFeatSummary);
			this->pnlFeatures->Controls->Add(this->chkRequireLogo);
			this->pnlFeatures->Controls->Add(this->chkRequirePattern);
			// 
			// UniformSetupForm
			// 
			this->AutoScaleDimensions = System::Drawing::SizeF(7, 15);
			this->AutoScaleMode = System::Windows::Forms::AutoScaleMode::Font;
			this->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(249)));
			this->ClientSize = System::Drawing::Size(1160, 830);
			this->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F, System::Drawing::FontStyle::Regular));
			this->MinimumSize = System::Drawing::Size(1040, 720);
			this->Name = L"UniformSetupForm";
			this->StartPosition = System::Windows::Forms::FormStartPosition::CenterScreen;
			this->Text = L"Uniform Setup";
			this->Controls->Add(this->pnlStage);
			this->Controls->Add(this->pnlRight);
			this->Controls->Add(this->pnlHeaderRule);
			this->Controls->Add(this->pnlHeader);
			this->FormClosing += gcnew System::Windows::Forms::FormClosingEventHandler(this, &UniformSetupForm::UniformSetupForm_FormClosing);
			this->Load += gcnew System::EventHandler(this, &UniformSetupForm::UniformSetupForm_Load);
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->picHistogram))->EndInit();
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->trkThreshold))->EndInit();
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->picSample))->EndInit();
			this->pnlHeader->ResumeLayout(false);
			this->pnlRight->ResumeLayout(false);
			this->grpSource->ResumeLayout(false);
			this->grpHistogram->ResumeLayout(false);
			this->grpTest->ResumeLayout(false);
			this->pnlStage->ResumeLayout(false);
			this->pnlStageCard->ResumeLayout(false);
			this->pnlFeatures->ResumeLayout(false);
			this->ResumeLayout(false);
		}
#pragma endregion

	private:
		void ReleaseNativeState();
		void StopCamera(bool keepLastFrame);
		void UpdateSamplePicture();
		void UpdateHistogramPreview();
		void UpdateMeanColorDisplay();
		void UpdateThresholdDisplay();
		void UpdateTestResultBadge();
		void UpdateModeBanner();
		double CurrentThreshold();
		System::String^ GetFeaturesFilePath();
		bool TestPasses();
		void EvaluateTestFeatures();
		void UpdateFeaturesCard();
		System::Void chkRequireLogo_CheckedChanged(System::Object^ sender, System::EventArgs^ e);
		System::Void chkRequirePattern_CheckedChanged(System::Object^ sender, System::EventArgs^ e);
		System::String^ GetReferenceFilePath();

		System::Void UniformSetupForm_Load(System::Object^ sender, System::EventArgs^ e);
		System::Void UniformSetupForm_FormClosing(System::Object^ sender, System::Windows::Forms::FormClosingEventArgs^ e);
		System::Void btnLoadImage_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void btnCamera_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void tmrCamera_Tick(System::Object^ sender, System::EventArgs^ e);
		System::Void picSample_MouseDown(System::Object^ sender, System::Windows::Forms::MouseEventArgs^ e);
		System::Void picSample_MouseMove(System::Object^ sender, System::Windows::Forms::MouseEventArgs^ e);
		System::Void picSample_MouseUp(System::Object^ sender, System::Windows::Forms::MouseEventArgs^ e);
		System::Void picSample_Paint(System::Object^ sender, System::Windows::Forms::PaintEventArgs^ e);
		System::Void picSample_Resize(System::Object^ sender, System::EventArgs^ e);
		System::Void trkThreshold_Scroll(System::Object^ sender, System::EventArgs^ e);
		System::Void btnTestImage_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void btnBackToRef_Click(System::Object^ sender, System::EventArgs^ e);
		System::Void btnSaveRef_Click(System::Object^ sender, System::EventArgs^ e);
	};
}
