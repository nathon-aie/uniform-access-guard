#include "AlertLogForm.h"
#include "AlertSystem.h"
#include "AppState.h"
#include "ImageUtils.h"
#include "UniformAnalysis.h"
#include "UniformSetupForm.h"

#pragma managed(push, off)
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#pragma managed(pop)

namespace {

	// =========================================================================
	// 1. Managed / UTF-8 / Audio Bridge Helpers
	// =========================================================================
	System::String^ Utf8ToManaged(const std::string& utf8) {
		if (utf8.empty()) {
			return System::String::Empty;
		}
		array<System::Byte>^ bytes = gcnew array<System::Byte>(static_cast<int>(utf8.size()));
		System::Runtime::InteropServices::Marshal::Copy(
			System::IntPtr(const_cast<char*>(utf8.data())),
			bytes,
			0,
			static_cast<int>(utf8.size()));
		return System::Text::Encoding::UTF8->GetString(bytes);
	}

	void ReplacePictureBoxImage(System::Windows::Forms::PictureBox^ pb, System::Drawing::Bitmap^ newBmp) {
		if (pb == nullptr) {
			if (newBmp != nullptr) {
				delete newBmp;
			}
			return;
		}
		System::Drawing::Image^ oldImg = pb->Image;
		pb->Image = newBmp;
		if (oldImg != nullptr) {
			delete oldImg;
		}
	}

	void __cdecl ManagedAlertSoundBridge() {
		try {
			System::String^ customWav = System::IO::Path::Combine(
				System::Windows::Forms::Application::StartupPath, L"alert.wav");
			if (System::IO::File::Exists(customWav)) {
				System::Media::SoundPlayer^ player = gcnew System::Media::SoundPlayer(customWav);
				try {
					player->Play();
				}
				finally {
					delete player;
				}
			}
			else {
				System::Media::SystemSounds::Exclamation->Play();
			}
		}
		catch (...) {
			// Never let an audio device failure interrupt detection or logging
		}
	}

} // namespace

namespace UniformAccessGuard {

	// =========================================================================
	// 2. Audio Bridge, Lifecycle & Form 2 Reference Sync
	// =========================================================================
	void AlertLogForm::EnsureAudioBridgeRegistered() {
		AlertSystem::setSoundCallback(&ManagedAlertSoundBridge);
		// Ensure evidence directory resolves next to the executable if still relative default
		if (AlertSystem::getEvidenceDirectory() == "alerts") {
			System::String^ defaultDir = System::IO::Path::Combine(
				System::Windows::Forms::Application::StartupPath, L"alerts");
			AlertSystem::setEvidenceDirectory(ImageUtils::ManagedToUtf8(defaultDir));
		}
	}

	void AlertLogForm::ReleasePreviewImages() {
		ReplacePictureBoxImage(this->picEvidence, nullptr);
		ReplacePictureBoxImage(this->picStatsChart, nullptr);
	}

	void AlertLogForm::TryLoadSavedUniformReference() {
		if (!AppState::get().refHist.empty()) {
			return;
		}
		System::String^ refFile = System::IO::Path::Combine(
			System::Windows::Forms::Application::StartupPath, L"uniform_ref.yml");
		if (!System::IO::File::Exists(refFile)) {
			return;
		}
		cv::Mat loadedHist;
		double loadedThreshold = AppState::get().threshold;
		cv::Scalar loadedMean;
		if (UniformAnalysis::loadUniformReference(
			ImageUtils::ManagedToUtf8(refFile), loadedHist, loadedThreshold, loadedMean) && !loadedHist.empty()) {
			AppState::get().refHist = loadedHist;
			AppState::get().threshold = loadedThreshold;
		}
	}

	void AlertLogForm::UpdateHeaderBanner() {
		const bool hasRef = !AppState::get().refHist.empty();
		const double threshold = AppState::get().threshold;
		m_lastHasRef = hasRef;
		m_lastThreshold = threshold;
		if (hasRef) {
			this->lblHeaderBanner->BackColor = System::Drawing::Color::FromArgb(236, 253, 245);
			this->lblHeaderBanner->ForeColor = System::Drawing::Color::FromArgb(6, 95, 70);
			this->lblHeaderBanner->Text = System::String::Format(
				System::Globalization::CultureInfo::InvariantCulture,
				L"เชื่อมต่อ Form 2 แล้ว (Threshold: {0:F2}) — หากทดสอบพบ FAIL ใน Form 2 จะแจ้งเตือนเข้าหน้านี้ทันที",
				threshold);
		}
		else {
			this->lblHeaderBanner->BackColor = System::Drawing::Color::FromArgb(254, 242, 242);
			this->lblHeaderBanner->ForeColor = System::Drawing::Color::FromArgb(153, 27, 27);
			this->lblHeaderBanner->Text = L"ยังไม่มีค่าอ้างอิงจาก Form 2 — กด 'ตั้งค่าเสื้อ (Form 2)' เพื่อตั้งค่าและทดสอบแจ้งเตือนสด";
		}
	}

	// =========================================================================
	// 3. Table, Evidence Preview & Statistics Chart Updates
	// =========================================================================
	void AlertLogForm::RefreshLog(bool selectLatest) {
		UpdateHeaderBanner();
		PopulateGrid(selectLatest);
		UpdateStatisticsAndChart();
	}

	void AlertLogForm::PopulateGrid(bool selectLatest) {
		const auto& events = AppState::get().events;
		const int totalEvents = static_cast<int>(events.size());

		int prevSelectedRow = -1;
		if (this->dgvAlerts->SelectedRows->Count > 0) {
			prevSelectedRow = this->dgvAlerts->SelectedRows[0]->Index;
		}

		m_isUpdatingGrid = true;
		try {
			this->dgvAlerts->Rows->Clear();
			for (int i = 0; i < totalEvents; ++i) {
				const AlertEvent& ev = events[static_cast<size_t>(i)];
				System::String^ idxText = (i + 1).ToString();
				System::String^ timeText = Utf8ToManaged(ev.time);
				System::String^ peopleText = ev.peopleInZone.ToString();
				System::String^ scoreText = System::String::Format(
					System::Globalization::CultureInfo::InvariantCulture, L"{0:F2}", ev.score);
				System::String^ statusText = L"ใส่ผิด";

				this->dgvAlerts->Rows->Add(idxText, timeText, peopleText, scoreText, statusText);
			}

			if (totalEvents > 0) {
				int targetRow = selectLatest ? (totalEvents - 1) : prevSelectedRow;
				if (targetRow < 0 || targetRow >= totalEvents) {
					targetRow = totalEvents - 1;
				}
				this->dgvAlerts->ClearSelection();
				this->dgvAlerts->Rows[targetRow]->Selected = true;
				this->dgvAlerts->FirstDisplayedScrollingRowIndex = std::max(0, targetRow - 6);
			}
		}
		finally {
			m_isUpdatingGrid = false;
		}

		m_lastEventCount = totalEvents;
		m_lastHistoryCount = static_cast<int>(AlertSystem::getPeopleHistory().size());

		UpdateSelectedEvidence();
	}

	void AlertLogForm::UpdateSelectedEvidence() {
		const auto& events = AppState::get().events;
		if (events.empty() || this->dgvAlerts->SelectedRows->Count == 0) {
			ReplacePictureBoxImage(this->picEvidence, nullptr);
			this->lblEvidenceInfo->Text = L"ยังไม่ได้เลือกรายการ — คลิกแถวในตารางเพื่อดูภาพหลักฐาน";
			return;
		}

		const int rowIdx = this->dgvAlerts->SelectedRows[0]->Index;
		if (rowIdx < 0 || rowIdx >= static_cast<int>(events.size())) {
			ReplacePictureBoxImage(this->picEvidence, nullptr);
			this->lblEvidenceInfo->Text = L"ไม่พบข้อมูลรายการที่เลือก";
			return;
		}

		const AlertEvent& ev = events[static_cast<size_t>(rowIdx)];
		System::String^ imgPath = Utf8ToManaged(ev.imagePath);
		System::String^ timeText = Utf8ToManaged(ev.time);

		if (System::String::IsNullOrWhiteSpace(imgPath) || !System::IO::File::Exists(imgPath)) {
			ReplacePictureBoxImage(this->picEvidence, nullptr);
			this->lblEvidenceInfo->Text = System::String::Format(
				L"#{0} | เวลา {1} | คะแนน {2:F2} — ไม่พบไฟล์ภาพหลักฐาน",
				rowIdx + 1, timeText, ev.score);
			return;
		}

		cv::Mat img = ImageUtils::LoadImageUnicode(imgPath);
		if (img.empty()) {
			ReplacePictureBoxImage(this->picEvidence, nullptr);
			this->lblEvidenceInfo->Text = System::String::Format(
				L"#{0} | เวลา {1} — ไม่สามารถเปิดไฟล์ภาพหลักฐานได้",
				rowIdx + 1, timeText);
			return;
		}

		ReplacePictureBoxImage(this->picEvidence, MatToBitmap(img));
		System::String^ fileName = System::IO::Path::GetFileName(imgPath);
		this->lblEvidenceInfo->Text = System::String::Format(
			L"#{0} | เวลา {1} | คนในโซน {2} | คะแนน {3:F2} | {4}",
			rowIdx + 1, timeText, ev.peopleInZone, ev.score, fileName);
	}

	void AlertLogForm::UpdateStatisticsAndChart() {
		const auto& events = AppState::get().events;
		const auto history = AlertSystem::getPeopleHistory();

		const int alertCount = AlertSystem::getTotalAlertCount(events);
		const int maxPeople = AlertSystem::getMaxPeopleInZone(events);

		this->lblStatsSummary->Text = System::String::Format(
			L"สถิติ — แจ้งเตือนวันนี้: {0} ครั้ง • คนในโซนสูงสุด: {1}",
			alertCount, maxPeople);

		const int w = std::max(320, this->picStatsChart->ClientSize.Width);
		const int h = std::max(140, this->picStatsChart->ClientSize.Height);
		cv::Mat chart = AlertSystem::renderStatsChart(history, events, w, h);
		ReplacePictureBoxImage(this->picStatsChart, MatToBitmap(chart));
	}

	// =========================================================================
	// 4. UI Event Handlers
	// =========================================================================
	System::Void AlertLogForm::AlertLogForm_Load(System::Object^, System::EventArgs^) {
		EnsureAudioBridgeRegistered();
		TryLoadSavedUniformReference();
		this->chkSound->Checked = AlertSystem::isSoundEnabled();
		RefreshLog(true);
		this->tmrRefresh->Start();
	}

	System::Void AlertLogForm::AlertLogForm_FormClosing(System::Object^, System::Windows::Forms::FormClosingEventArgs^) {
		if (this->tmrRefresh->Enabled) {
			this->tmrRefresh->Stop();
		}
		if (m_form2 != nullptr && !m_form2->IsDisposed) {
			m_form2->Close();
			m_form2 = nullptr;
		}
	}

	System::Void AlertLogForm::dgvAlerts_SelectionChanged(System::Object^, System::EventArgs^) {
		if (m_isUpdatingGrid) {
			return;
		}
		UpdateSelectedEvidence();
	}

	System::Void AlertLogForm::btnOpenForm2_Click(System::Object^, System::EventArgs^) {
		EnsureAudioBridgeRegistered();
		if (m_form2 == nullptr || m_form2->IsDisposed) {
			m_form2 = gcnew UniformSetupForm();
			m_form2->StartPosition = FormStartPosition::Manual;
			m_form2->Location = System::Drawing::Point(
				std::max(0, this->Location.X + 40),
				std::max(0, this->Location.Y + 40));
			m_form2->Show(this);
		}
		else {
			if (m_form2->WindowState == FormWindowState::Minimized) {
				m_form2->WindowState = FormWindowState::Normal;
			}
			m_form2->BringToFront();
			m_form2->Activate();
		}
	}

	System::Void AlertLogForm::btnExportCsv_Click(System::Object^, System::EventArgs^) {
		const auto& events = AppState::get().events;
		if (events.empty()) {
			MessageBox::Show(
				L"ยังไม่มีรายการแจ้งเตือนสำหรับส่งออก CSV",
				L"ส่งออก CSV",
				MessageBoxButtons::OK,
				MessageBoxIcon::Information);
			return;
		}

		this->saveCsvDialog->FileName = System::String::Format(
			L"alert_log_{0}.csv",
			System::DateTime::Now.ToString(L"yyyyMMdd_HHmmss"));

		if (this->saveCsvDialog->ShowDialog(this) != System::Windows::Forms::DialogResult::OK) {
			return;
		}

		const std::string targetPath = ImageUtils::ManagedToUtf8(this->saveCsvDialog->FileName);
		if (AlertSystem::exportEventsToCsv(targetPath, events)) {
			MessageBox::Show(
				System::String::Format(
					L"ส่งออกข้อมูล {0} รายการเรียบร้อยแล้ว\n{1}",
					events.size(), this->saveCsvDialog->FileName),
				L"ส่งออก CSV สำเร็จ",
				MessageBoxButtons::OK,
				MessageBoxIcon::Information);
		}
		else {
			MessageBox::Show(
				L"ไม่สามารถบันทึกไฟล์ CSV ได้ กรุณาตรวจสอบว่าไฟล์ไม่ได้ถูกเปิดค้างไว้ใน Excel",
				L"เกิดข้อผิดพลาด",
				MessageBoxButtons::OK,
				MessageBoxIcon::Error);
		}
	}

	System::Void AlertLogForm::btnClearLog_Click(System::Object^, System::EventArgs^) {
		if (AppState::get().events.empty() && AlertSystem::getPeopleHistory().empty()) {
			return;
		}

		System::Windows::Forms::DialogResult confirm = MessageBox::Show(
			L"ต้องการล้างรายการแจ้งเตือนและสถิติทั้งหมดใช่หรือไม่?",
			L"ยืนยันการล้างบันทึก",
			MessageBoxButtons::YesNo,
			MessageBoxIcon::Question);

		if (confirm != System::Windows::Forms::DialogResult::Yes) {
			return;
		}

		AppState::get().events.clear();
		AlertSystem::resetState();
		RefreshLog(false);
	}

	System::Void AlertLogForm::chkSound_CheckedChanged(System::Object^, System::EventArgs^) {
		AlertSystem::setSoundEnabled(this->chkSound->Checked);
	}

	System::Void AlertLogForm::btnSimulate_Click(System::Object^, System::EventArgs^) {
		EnsureAudioBridgeRegistered();
		if (AlertSystem::triggerSimulatedAlert()) {
			RefreshLog(true);
		}
	}

	System::Void AlertLogForm::tmrRefresh_Tick(System::Object^, System::EventArgs^) {
		const bool currentHasRef = !AppState::get().refHist.empty();
		const double currentThreshold = AppState::get().threshold;
		if (currentHasRef != m_lastHasRef || std::abs(currentThreshold - m_lastThreshold) > 1e-6) {
			UpdateHeaderBanner();
		}

		const int currentEvents = static_cast<int>(AppState::get().events.size());
		const int currentHistory = static_cast<int>(AlertSystem::getPeopleHistory().size());

		if (currentEvents != m_lastEventCount) {
			const bool wasAtLatest = (m_lastEventCount == 0) ||
				(this->dgvAlerts->SelectedRows->Count > 0 &&
					this->dgvAlerts->SelectedRows[0]->Index == m_lastEventCount - 1);
			RefreshLog(wasAtLatest);
		}
		else if (currentHistory != m_lastHistoryCount) {
			m_lastHistoryCount = currentHistory;
			UpdateStatisticsAndChart();
		}
	}

	System::Void AlertLogForm::picStatsChart_Resize(System::Object^, System::EventArgs^) {
		if (!this->IsHandleCreated) {
			return;
		}
		UpdateStatisticsAndChart();
	}

} // namespace UniformAccessGuard
