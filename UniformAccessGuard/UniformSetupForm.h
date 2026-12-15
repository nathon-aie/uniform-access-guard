#pragma once

// Forward declaration keeps OpenCV headers out of the Form header
// so Visual Studio 2026 Windows Forms Designer can load this file cleanly.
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

	private: System::Windows::Forms::Label^ lblModeBanner;
	private: System::Windows::Forms::PictureBox^ picSample;
	private: System::Windows::Forms::Label^ lblRoiStatus;
	private: System::Windows::Forms::Panel^ pnlRight;
	private: System::Windows::Forms::Button^ btnLoadImage;
	private: System::Windows::Forms::Button^ btnCamera;
	private: System::Windows::Forms::GroupBox^ grpHistogram;
	private: System::Windows::Forms::PictureBox^ picHistogram;
	private: System::Windows::Forms::Panel^ pnlMeanColor;
	private: System::Windows::Forms::Label^ lblMeanColorTitle;
	private: System::Windows::Forms::Label^ lblMeanColorInfo;
	private: System::Windows::Forms::GroupBox^ grpThreshold;
	private: System::Windows::Forms::Label^ lblThreshold;
	private: System::Windows::Forms::TrackBar^ trkThreshold;
	private: System::Windows::Forms::GroupBox^ grpTest;
	private: System::Windows::Forms::Button^ btnTestImage;
	private: System::Windows::Forms::Button^ btnBackToRef;
	private: System::Windows::Forms::Label^ lblTestResult;
	private: System::Windows::Forms::Button^ btnSaveRef;
	private: System::Windows::Forms::Timer^ tmrCamera;
	private: System::Windows::Forms::OpenFileDialog^ openImageDialog;
	private: System::ComponentModel::IContainer^ components;

#pragma region Windows Form Designer generated code
		void InitializeComponent(void)
		{
			this->components = (gcnew System::ComponentModel::Container());
			this->lblModeBanner = (gcnew System::Windows::Forms::Label());
			this->picSample = (gcnew System::Windows::Forms::PictureBox());
			this->lblRoiStatus = (gcnew System::Windows::Forms::Label());
			this->pnlRight = (gcnew System::Windows::Forms::Panel());
			this->btnSaveRef = (gcnew System::Windows::Forms::Button());
			this->grpTest = (gcnew System::Windows::Forms::GroupBox());
			this->lblTestResult = (gcnew System::Windows::Forms::Label());
			this->btnBackToRef = (gcnew System::Windows::Forms::Button());
			this->btnTestImage = (gcnew System::Windows::Forms::Button());
			this->grpThreshold = (gcnew System::Windows::Forms::GroupBox());
			this->trkThreshold = (gcnew System::Windows::Forms::TrackBar());
			this->lblThreshold = (gcnew System::Windows::Forms::Label());
			this->grpHistogram = (gcnew System::Windows::Forms::GroupBox());
			this->lblMeanColorInfo = (gcnew System::Windows::Forms::Label());
			this->lblMeanColorTitle = (gcnew System::Windows::Forms::Label());
			this->pnlMeanColor = (gcnew System::Windows::Forms::Panel());
			this->picHistogram = (gcnew System::Windows::Forms::PictureBox());
			this->btnCamera = (gcnew System::Windows::Forms::Button());
			this->btnLoadImage = (gcnew System::Windows::Forms::Button());
			this->tmrCamera = (gcnew System::Windows::Forms::Timer(this->components));
			this->openImageDialog = (gcnew System::Windows::Forms::OpenFileDialog());
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->picSample))->BeginInit();
			this->pnlRight->SuspendLayout();
			this->grpTest->SuspendLayout();
			this->grpThreshold->SuspendLayout();
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->trkThreshold))->BeginInit();
			this->grpHistogram->SuspendLayout();
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->picHistogram))->BeginInit();
			this->SuspendLayout();
			// 
			// lblModeBanner
			// 
			this->lblModeBanner->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(((System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Left)
				| System::Windows::Forms::AnchorStyles::Right));
			this->lblModeBanner->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(235)), static_cast<System::Int32>(static_cast<System::Byte>(242)),
				static_cast<System::Int32>(static_cast<System::Byte>(252)));
			this->lblModeBanner->BorderStyle = System::Windows::Forms::BorderStyle::FixedSingle;
			this->lblModeBanner->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F, System::Drawing::FontStyle::Bold));
			this->lblModeBanner->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(30)), static_cast<System::Int32>(static_cast<System::Byte>(64)),
				static_cast<System::Int32>(static_cast<System::Byte>(120)));
			this->lblModeBanner->Location = System::Drawing::Point(16, 12);
			this->lblModeBanner->Name = L"lblModeBanner";
			this->lblModeBanner->Padding = System::Windows::Forms::Padding(8, 0, 8, 0);
			this->lblModeBanner->Size = System::Drawing::Size(612, 28);
			this->lblModeBanner->TabIndex = 0;
			this->lblModeBanner->Text = L"Mode: Reference Uniform - Load an image or capture camera, then drag ROI on the shirt";
			this->lblModeBanner->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// picSample
			// 
			this->picSample->Anchor = static_cast<System::Windows::Forms::AnchorStyles>((((System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Bottom)
				| System::Windows::Forms::AnchorStyles::Left)
				| System::Windows::Forms::AnchorStyles::Right));
			this->picSample->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(242)), static_cast<System::Int32>(static_cast<System::Byte>(244)),
				static_cast<System::Int32>(static_cast<System::Byte>(248)));
			this->picSample->BorderStyle = System::Windows::Forms::BorderStyle::FixedSingle;
			this->picSample->Cursor = System::Windows::Forms::Cursors::Cross;
			this->picSample->Location = System::Drawing::Point(16, 46);
			this->picSample->Name = L"picSample";
			this->picSample->Size = System::Drawing::Size(612, 550);
			this->picSample->SizeMode = System::Windows::Forms::PictureBoxSizeMode::Zoom;
			this->picSample->TabIndex = 1;
			this->picSample->TabStop = false;
			this->picSample->Paint += gcnew System::Windows::Forms::PaintEventHandler(this, &UniformSetupForm::picSample_Paint);
			this->picSample->MouseDown += gcnew System::Windows::Forms::MouseEventHandler(this, &UniformSetupForm::picSample_MouseDown);
			this->picSample->MouseMove += gcnew System::Windows::Forms::MouseEventHandler(this, &UniformSetupForm::picSample_MouseMove);
			this->picSample->MouseUp += gcnew System::Windows::Forms::MouseEventHandler(this, &UniformSetupForm::picSample_MouseUp);
			this->picSample->Resize += gcnew System::EventHandler(this, &UniformSetupForm::picSample_Resize);
			// 
			// lblRoiStatus
			// 
			this->lblRoiStatus->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(((System::Windows::Forms::AnchorStyles::Bottom | System::Windows::Forms::AnchorStyles::Left)
				| System::Windows::Forms::AnchorStyles::Right));
			this->lblRoiStatus->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.75F));
			this->lblRoiStatus->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(75)), static_cast<System::Int32>(static_cast<System::Byte>(85)),
				static_cast<System::Int32>(static_cast<System::Byte>(99)));
			this->lblRoiStatus->Location = System::Drawing::Point(16, 602);
			this->lblRoiStatus->Name = L"lblRoiStatus";
			this->lblRoiStatus->Size = System::Drawing::Size(612, 34);
			this->lblRoiStatus->TabIndex = 2;
			this->lblRoiStatus->Text = L"No image loaded. Click 'Load Image' or 'Capture Camera' to begin.";
			this->lblRoiStatus->TextAlign = System::Drawing::ContentAlignment::MiddleLeft;
			// 
			// pnlRight
			// 
			this->pnlRight->Anchor = static_cast<System::Windows::Forms::AnchorStyles>(((System::Windows::Forms::AnchorStyles::Top | System::Windows::Forms::AnchorStyles::Bottom)
				| System::Windows::Forms::AnchorStyles::Right));
			this->pnlRight->Controls->Add(this->btnSaveRef);
			this->pnlRight->Controls->Add(this->grpTest);
			this->pnlRight->Controls->Add(this->grpThreshold);
			this->pnlRight->Controls->Add(this->grpHistogram);
			this->pnlRight->Controls->Add(this->btnCamera);
			this->pnlRight->Controls->Add(this->btnLoadImage);
			this->pnlRight->Location = System::Drawing::Point(644, 12);
			this->pnlRight->Name = L"pnlRight";
			this->pnlRight->Size = System::Drawing::Size(400, 624);
			this->pnlRight->TabIndex = 3;
			// 
			// btnLoadImage
			// 
			this->btnLoadImage->BackColor = System::Drawing::Color::White;
			this->btnLoadImage->FlatStyle = System::Windows::Forms::FlatStyle::System;
			this->btnLoadImage->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.5F, System::Drawing::FontStyle::Regular));
			this->btnLoadImage->Location = System::Drawing::Point(0, 0);
			this->btnLoadImage->Name = L"btnLoadImage";
			this->btnLoadImage->Size = System::Drawing::Size(194, 38);
			this->btnLoadImage->TabIndex = 0;
			this->btnLoadImage->Text = L"Load Image";
			this->btnLoadImage->UseVisualStyleBackColor = true;
			this->btnLoadImage->Click += gcnew System::EventHandler(this, &UniformSetupForm::btnLoadImage_Click);
			// 
			// btnCamera
			// 
			this->btnCamera->BackColor = System::Drawing::Color::White;
			this->btnCamera->FlatStyle = System::Windows::Forms::FlatStyle::System;
			this->btnCamera->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.5F, System::Drawing::FontStyle::Regular));
			this->btnCamera->Location = System::Drawing::Point(206, 0);
			this->btnCamera->Name = L"btnCamera";
			this->btnCamera->Size = System::Drawing::Size(194, 38);
			this->btnCamera->TabIndex = 1;
			this->btnCamera->Text = L"Capture Camera";
			this->btnCamera->UseVisualStyleBackColor = true;
			this->btnCamera->Click += gcnew System::EventHandler(this, &UniformSetupForm::btnCamera_Click);
			// 
			// grpHistogram
			// 
			this->grpHistogram->Controls->Add(this->lblMeanColorInfo);
			this->grpHistogram->Controls->Add(this->lblMeanColorTitle);
			this->grpHistogram->Controls->Add(this->pnlMeanColor);
			this->grpHistogram->Controls->Add(this->picHistogram);
			this->grpHistogram->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F, System::Drawing::FontStyle::Bold));
			this->grpHistogram->Location = System::Drawing::Point(0, 48);
			this->grpHistogram->Name = L"grpHistogram";
			this->grpHistogram->Size = System::Drawing::Size(400, 310);
			this->grpHistogram->TabIndex = 2;
			this->grpHistogram->TabStop = false;
			this->grpHistogram->Text = L"H-S Histogram & Color (ROI)";
			// 
			// picHistogram
			// 
			this->picHistogram->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(250)), static_cast<System::Int32>(static_cast<System::Byte>(251)),
				static_cast<System::Int32>(static_cast<System::Byte>(253)));
			this->picHistogram->BorderStyle = System::Windows::Forms::BorderStyle::FixedSingle;
			this->picHistogram->Location = System::Drawing::Point(10, 22);
			this->picHistogram->Name = L"picHistogram";
			this->picHistogram->Size = System::Drawing::Size(380, 218);
			this->picHistogram->SizeMode = System::Windows::Forms::PictureBoxSizeMode::StretchImage;
			this->picHistogram->TabIndex = 0;
			this->picHistogram->TabStop = false;
			// 
			// pnlMeanColor
			// 
			this->pnlMeanColor->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(210)), static_cast<System::Int32>(static_cast<System::Byte>(214)),
				static_cast<System::Int32>(static_cast<System::Byte>(220)));
			this->pnlMeanColor->BorderStyle = System::Windows::Forms::BorderStyle::FixedSingle;
			this->pnlMeanColor->Location = System::Drawing::Point(10, 250);
			this->pnlMeanColor->Name = L"pnlMeanColor";
			this->pnlMeanColor->Size = System::Drawing::Size(58, 46);
			this->pnlMeanColor->TabIndex = 1;
			// 
			// lblMeanColorTitle
			// 
			this->lblMeanColorTitle->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F, System::Drawing::FontStyle::Bold));
			this->lblMeanColorTitle->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(31)),
				static_cast<System::Int32>(static_cast<System::Byte>(41)), static_cast<System::Int32>(static_cast<System::Byte>(55)));
			this->lblMeanColorTitle->Location = System::Drawing::Point(76, 250);
			this->lblMeanColorTitle->Name = L"lblMeanColorTitle";
			this->lblMeanColorTitle->Size = System::Drawing::Size(314, 18);
			this->lblMeanColorTitle->TabIndex = 2;
			this->lblMeanColorTitle->Text = L"Mean Color";
			// 
			// lblMeanColorInfo
			// 
			this->lblMeanColorInfo->Font = (gcnew System::Drawing::Font(L"Segoe UI", 8.5F, System::Drawing::FontStyle::Regular));
			this->lblMeanColorInfo->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(75)),
				static_cast<System::Int32>(static_cast<System::Byte>(85)), static_cast<System::Int32>(static_cast<System::Byte>(99)));
			this->lblMeanColorInfo->Location = System::Drawing::Point(76, 270);
			this->lblMeanColorInfo->Name = L"lblMeanColorInfo";
			this->lblMeanColorInfo->Size = System::Drawing::Size(314, 28);
			this->lblMeanColorInfo->TabIndex = 3;
			this->lblMeanColorInfo->Text = L"RGB: --, --, --  |  HSV: --, --, --";
			// 
			// grpThreshold
			// 
			this->grpThreshold->Controls->Add(this->trkThreshold);
			this->grpThreshold->Controls->Add(this->lblThreshold);
			this->grpThreshold->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F, System::Drawing::FontStyle::Bold));
			this->grpThreshold->Location = System::Drawing::Point(0, 364);
			this->grpThreshold->Name = L"grpThreshold";
			this->grpThreshold->Size = System::Drawing::Size(400, 86);
			this->grpThreshold->TabIndex = 3;
			this->grpThreshold->TabStop = false;
			this->grpThreshold->Text = L"Similarity Threshold";
			// 
			// lblThreshold
			// 
			this->lblThreshold->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.5F, System::Drawing::FontStyle::Bold));
			this->lblThreshold->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(31)), static_cast<System::Int32>(static_cast<System::Byte>(41)),
				static_cast<System::Int32>(static_cast<System::Byte>(55)));
			this->lblThreshold->Location = System::Drawing::Point(12, 20);
			this->lblThreshold->Name = L"lblThreshold";
			this->lblThreshold->Size = System::Drawing::Size(376, 20);
			this->lblThreshold->TabIndex = 0;
			this->lblThreshold->Text = L"Threshold: 0.60";
			// 
			// trkThreshold
			// 
			this->trkThreshold->Location = System::Drawing::Point(10, 40);
			this->trkThreshold->Maximum = 100;
			this->trkThreshold->Name = L"trkThreshold";
			this->trkThreshold->Size = System::Drawing::Size(380, 45);
			this->trkThreshold->TabIndex = 1;
			this->trkThreshold->TickFrequency = 10;
			this->trkThreshold->Value = 60;
			this->trkThreshold->Scroll += gcnew System::EventHandler(this, &UniformSetupForm::trkThreshold_Scroll);
			// 
			// grpTest
			// 
			this->grpTest->Controls->Add(this->lblTestResult);
			this->grpTest->Controls->Add(this->btnBackToRef);
			this->grpTest->Controls->Add(this->btnTestImage);
			this->grpTest->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F, System::Drawing::FontStyle::Bold));
			this->grpTest->Location = System::Drawing::Point(0, 458);
			this->grpTest->Name = L"grpTest";
			this->grpTest->Size = System::Drawing::Size(400, 108);
			this->grpTest->TabIndex = 4;
			this->grpTest->TabStop = false;
			this->grpTest->Text = L"Test with Another Image";
			// 
			// btnTestImage
			// 
			this->btnTestImage->FlatStyle = System::Windows::Forms::FlatStyle::System;
			this->btnTestImage->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.25F, System::Drawing::FontStyle::Regular));
			this->btnTestImage->Location = System::Drawing::Point(12, 24);
			this->btnTestImage->Name = L"btnTestImage";
			this->btnTestImage->Size = System::Drawing::Size(238, 34);
			this->btnTestImage->TabIndex = 0;
			this->btnTestImage->Text = L"Test Image...";
			this->btnTestImage->UseVisualStyleBackColor = true;
			this->btnTestImage->Click += gcnew System::EventHandler(this, &UniformSetupForm::btnTestImage_Click);
			// 
			// btnBackToRef
			// 
			this->btnBackToRef->Enabled = false;
			this->btnBackToRef->FlatStyle = System::Windows::Forms::FlatStyle::System;
			this->btnBackToRef->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.25F, System::Drawing::FontStyle::Regular));
			this->btnBackToRef->Location = System::Drawing::Point(258, 24);
			this->btnBackToRef->Name = L"btnBackToRef";
			this->btnBackToRef->Size = System::Drawing::Size(130, 34);
			this->btnBackToRef->TabIndex = 1;
			this->btnBackToRef->Text = L"Back to Ref";
			this->btnBackToRef->UseVisualStyleBackColor = true;
			this->btnBackToRef->Click += gcnew System::EventHandler(this, &UniformSetupForm::btnBackToRef_Click);
			// 
			// lblTestResult
			// 
			this->lblTestResult->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(243)), static_cast<System::Int32>(static_cast<System::Byte>(244)),
				static_cast<System::Int32>(static_cast<System::Byte>(246)));
			this->lblTestResult->BorderStyle = System::Windows::Forms::BorderStyle::FixedSingle;
			this->lblTestResult->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.5F, System::Drawing::FontStyle::Bold));
			this->lblTestResult->ForeColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(75)), static_cast<System::Int32>(static_cast<System::Byte>(85)),
				static_cast<System::Int32>(static_cast<System::Byte>(99)));
			this->lblTestResult->Location = System::Drawing::Point(12, 66);
			this->lblTestResult->Name = L"lblTestResult";
			this->lblTestResult->Size = System::Drawing::Size(376, 30);
			this->lblTestResult->TabIndex = 2;
			this->lblTestResult->Text = L"Score: --  (Select ROI first, then click Test Image)";
			this->lblTestResult->TextAlign = System::Drawing::ContentAlignment::MiddleCenter;
			// 
			// btnSaveRef
			// 
			this->btnSaveRef->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(34)), static_cast<System::Int32>(static_cast<System::Byte>(139)),
				static_cast<System::Int32>(static_cast<System::Byte>(84)));
			this->btnSaveRef->FlatAppearance->BorderSize = 0;
			this->btnSaveRef->FlatStyle = System::Windows::Forms::FlatStyle::Flat;
			this->btnSaveRef->Font = (gcnew System::Drawing::Font(L"Segoe UI", 10.0F, System::Drawing::FontStyle::Bold));
			this->btnSaveRef->ForeColor = System::Drawing::Color::White;
			this->btnSaveRef->Location = System::Drawing::Point(0, 576);
			this->btnSaveRef->Name = L"btnSaveRef";
			this->btnSaveRef->Size = System::Drawing::Size(400, 44);
			this->btnSaveRef->TabIndex = 5;
			this->btnSaveRef->Text = L"Save Reference";
			this->btnSaveRef->UseVisualStyleBackColor = false;
			this->btnSaveRef->Click += gcnew System::EventHandler(this, &UniformSetupForm::btnSaveRef_Click);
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
			this->openImageDialog->Title = L"Select Uniform Image";
			// 
			// UniformSetupForm
			// 
			this->AutoScaleDimensions = System::Drawing::SizeF(7, 15);
			this->AutoScaleMode = System::Windows::Forms::AutoScaleMode::Font;
			this->BackColor = System::Drawing::Color::FromArgb(static_cast<System::Int32>(static_cast<System::Byte>(248)), static_cast<System::Int32>(static_cast<System::Byte>(250)),
				static_cast<System::Int32>(static_cast<System::Byte>(252)));
			this->ClientSize = System::Drawing::Size(1060, 648);
			this->Controls->Add(this->pnlRight);
			this->Controls->Add(this->lblRoiStatus);
			this->Controls->Add(this->picSample);
			this->Controls->Add(this->lblModeBanner);
			this->Font = (gcnew System::Drawing::Font(L"Segoe UI", 9.0F));
			this->MinimumSize = System::Drawing::Size(960, 690);
			this->Name = L"UniformSetupForm";
			this->StartPosition = System::Windows::Forms::FormStartPosition::CenterScreen;
			this->Text = L"Uniform Setup";
			this->FormClosing += gcnew System::Windows::Forms::FormClosingEventHandler(this, &UniformSetupForm::UniformSetupForm_FormClosing);
			this->Load += gcnew System::EventHandler(this, &UniformSetupForm::UniformSetupForm_Load);
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->picSample))->EndInit();
			this->pnlRight->ResumeLayout(false);
			this->grpTest->ResumeLayout(false);
			this->grpThreshold->ResumeLayout(false);
			this->grpThreshold->PerformLayout();
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->trkThreshold))->EndInit();
			this->grpHistogram->ResumeLayout(false);
			(cli::safe_cast<System::ComponentModel::ISupportInitialize^>(this->picHistogram))->EndInit();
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
