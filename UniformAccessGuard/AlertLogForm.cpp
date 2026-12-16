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
	}

	void AlertLogForm::ReleasePreviewImages() {
		ReplacePictureBoxImage(this->picEvidence, nullptr);
		ReplacePictureBoxImage(this->picStatsChart, nullptr);
		m_displayedEvidenceIndex = -1;
		m_displayedEvidencePath = nullptr;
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
		const AlertSystem::LiveZoneStatus live = AlertSystem::getLiveZoneStatus();
		m_lastHasRef = hasRef;
		m_lastThreshold = threshold;
		m_lastLivePeople = live.peopleInZone;
		m_lastLiveViolation = live.hasViolation;

		if (live.peopleInZone > 0 && live.hasViolation) {
			this->lblHeaderBanner->BackColor = System::Drawing::Color::FromArgb(254, 226, 226);
			this->lblHeaderBanner->ForeColor = System::Drawing::Color::FromArgb(185, 28, 28);
			this->lblHeaderBanner->Text = System::String::Format(
				L"  [เตือน] อยู่ในโซนอันตราย ({0} คน) — พบผู้แต่งกายไม่ถูกต้องในโซนที่กำหนดใน Form 1!",
				live.peopleInZone);
		}
		else if (live.peopleInZone > 0) {
			this->lblHeaderBanner->BackColor = System::Drawing::Color::FromArgb(254, 243, 199);
			this->lblHeaderBanner->ForeColor = System::Drawing::Color::FromArgb(146, 64, 14);
			this->lblHeaderBanner->Text = System::String::Format(
				L"  [แจ้งเตือนโซน] อยู่ในโซนอันตราย ({0} คน) — ตรวจพบคนอยู่ในโซนที่ลากไว้ใน Form 1",
				live.peopleInZone);
		}
		else if (hasRef) {
			this->lblHeaderBanner->BackColor = System::Drawing::Color::FromArgb(236, 253, 245);
			this->lblHeaderBanner->ForeColor = System::Drawing::Color::FromArgb(6, 95, 70);
			this->lblHeaderBanner->Text = System::String::Format(
				System::Globalization::CultureInfo::InvariantCulture,
				L"  พร้อมใช้งาน — ไม่มีคนในโซนอันตราย | อ้างอิงเสื้อจาก Form 2 แล้ว (Threshold: {0:F2})",
				threshold);
		}
		else {
			this->lblHeaderBanner->BackColor = System::Drawing::Color::FromArgb(254, 242, 242);
			this->lblHeaderBanner->ForeColor = System::Drawing::Color::FromArgb(153, 27, 27);
			this->lblHeaderBanner->Text = L"  พร้อมบันทึกการเข้าโซนอันตราย — ยังไม่มีค่าอ้างอิงเสื้อจาก Form 2 (กด 'ตั้งค่าเสื้อ (Form 2)' เพื่อตรวจเสื้อ)";
		}
	}

	// =========================================================================
	// 3. Table, Evidence Preview & Statistics Chart Updates
	// =========================================================================
	void AlertLogForm::RefreshLog(bool selectLatest) {
		UpdateHeaderBanner();
		PopulateGrid(selectLatest);
		this->lblEmptyState->Visible = (this->dgvAlerts->Rows->Count == 0);
		UpdateStatisticsAndChart();
	}

	void AlertLogForm::PopulateGrid(bool selectLatest) {
		const std::vector<AlertEvent> events = AlertSystem::getEventsSnapshot();
		const std::vector<AlertSystem::AlertKind> kinds = AlertSystem::getEventKindsSnapshot();
		const int totalEvents = static_cast<int>(events.size());

		int prevSelectedRow = -1;
		if (this->dgvAlerts->SelectedRows->Count > 0) {
			prevSelectedRow = this->dgvAlerts->SelectedRows[0]->Index;
		}

		const int existingRows = this->dgvAlerts->Rows->Count;
		bool canAppendOnly = (existingRows > 0 && existingRows <= totalEvents);
		if (canAppendOnly) {
			System::String^ firstGridTime = safe_cast<System::String^>(this->dgvAlerts->Rows[0]->Cells[1]->Value);
			System::String^ firstEventTime = Utf8ToManaged(events[0].time);
			if (firstGridTime != firstEventTime) {
				canAppendOnly = false;
			}
		}

		m_isUpdatingGrid = true;
		try {
			int startIndex = 0;
			if (!canAppendOnly) {
				this->dgvAlerts->Rows->Clear();
				m_displayedEvidenceIndex = -1;
				m_displayedEvidencePath = nullptr;
			}
			else {
				startIndex = existingRows;
			}

			for (int i = startIndex; i < totalEvents; ++i) {
				const AlertEvent& ev = events[static_cast<size_t>(i)];
				const AlertSystem::AlertKind kind = (static_cast<size_t>(i) < kinds.size())
					? kinds[static_cast<size_t>(i)]
					: AlertSystem::AlertKind::WrongUniformInZone;
				System::String^ idxText = (i + 1).ToString();
				System::String^ timeText = Utf8ToManaged(ev.time);
				System::String^ peopleText = ev.peopleInZone.ToString();
				System::String^ scoreText = System::String::Format(
					System::Globalization::CultureInfo::InvariantCulture, L"{0:F2}", ev.score);
				System::String^ statusText = (kind == AlertSystem::AlertKind::EnteredDangerZone)
					? L"อยู่ในโซนอันตราย"
					: L"อยู่ในโซนอันตราย (ใส่ผิด)";

				const int addedRow = this->dgvAlerts->Rows->Add(idxText, timeText, peopleText, scoreText, statusText);
				if (kind == AlertSystem::AlertKind::EnteredDangerZone) {
					this->dgvAlerts->Rows[addedRow]->Cells[4]->Style->ForeColor = System::Drawing::Color::FromArgb(180, 83, 9);
					this->dgvAlerts->Rows[addedRow]->Cells[4]->Style->SelectionForeColor = System::Drawing::Color::FromArgb(146, 64, 14);
				}
			}

			if (totalEvents > 0) {
				int targetRow = selectLatest ? (totalEvents - 1) : prevSelectedRow;
				if (targetRow < 0 || targetRow >= totalEvents) {
					targetRow = totalEvents - 1;
				}
				const bool selectionChanged = (targetRow != prevSelectedRow) || !canAppendOnly;
				if (selectionChanged) {
					this->dgvAlerts->ClearSelection();
					if (this->dgvAlerts->Rows[targetRow]->Cells->Count > 0 &&
						this->dgvAlerts->Rows[targetRow]->Cells[0]->Visible) {
						this->dgvAlerts->CurrentCell = this->dgvAlerts->Rows[targetRow]->Cells[0];
					}
					this->dgvAlerts->Rows[targetRow]->Selected = true;
					try {
						if (this->dgvAlerts->DisplayedRowCount(false) > 0) {
							this->dgvAlerts->FirstDisplayedScrollingRowIndex = std::max(0, targetRow - 6);
						}
					}
					catch (System::Exception^) {
						// Ignore scroll adjustment if form is minimized or control has zero visible row height
					}
				}
			}
		}
		finally {
			m_isUpdatingGrid = false;
		}

		m_lastEventCount = totalEvents;
		m_lastEventsVersion = AlertSystem::getEventsVersion();
		m_lastHistoryVersion = AlertSystem::getHistoryVersion();

		UpdateSelectedEvidence();
	}

	void AlertLogForm::UpdateSelectedEvidence() {
		const std::vector<AlertEvent> events = AlertSystem::getEventsSnapshot();
		if (events.empty() || this->dgvAlerts->SelectedRows->Count == 0) {
			ReplacePictureBoxImage(this->picEvidence, nullptr);
			m_displayedEvidenceIndex = -1;
			m_displayedEvidencePath = nullptr;
			this->lblEvidenceInfo->Text = L"ยังไม่ได้เลือกรายการ — คลิกแถวในตารางเพื่อดูภาพหลักฐาน";
			return;
		}

		const int rowIdx = this->dgvAlerts->SelectedRows[0]->Index;
		if (rowIdx < 0 || rowIdx >= static_cast<int>(events.size())) {
			ReplacePictureBoxImage(this->picEvidence, nullptr);
			m_displayedEvidenceIndex = -1;
			m_displayedEvidencePath = nullptr;
			this->lblEvidenceInfo->Text = L"ไม่พบข้อมูลรายการที่เลือก";
			return;
		}

		const AlertEvent& ev = events[static_cast<size_t>(rowIdx)];
		const AlertSystem::AlertKind kind = AlertSystem::getEventKindAt(static_cast<size_t>(rowIdx));
		System::String^ statusText = (kind == AlertSystem::AlertKind::EnteredDangerZone)
			? L"อยู่ในโซนอันตราย"
			: L"อยู่ในโซนอันตราย (ใส่ผิด)";
		System::String^ imgPath = Utf8ToManaged(ev.imagePath);
		System::String^ timeText = Utf8ToManaged(ev.time);

		if (rowIdx == m_displayedEvidenceIndex &&
			imgPath == m_displayedEvidencePath &&
			this->picEvidence->Image != nullptr) {
			return;
		}

		if (System::String::IsNullOrWhiteSpace(imgPath) || !System::IO::File::Exists(imgPath)) {
			ReplacePictureBoxImage(this->picEvidence, nullptr);
			m_displayedEvidenceIndex = rowIdx;
			m_displayedEvidencePath = imgPath;
			this->lblEvidenceInfo->Text = System::String::Format(
				System::Globalization::CultureInfo::InvariantCulture,
				L"#{0} | เวลา {1} | คะแนน {2:F2} — ไม่พบไฟล์ภาพหลักฐาน",
				rowIdx + 1, timeText, ev.score);
			return;
		}

		cv::Mat img = ImageUtils::LoadImageUnicode(imgPath);
		if (img.empty()) {
			ReplacePictureBoxImage(this->picEvidence, nullptr);
			m_displayedEvidenceIndex = rowIdx;
			m_displayedEvidencePath = imgPath;
			this->lblEvidenceInfo->Text = System::String::Format(
				System::Globalization::CultureInfo::InvariantCulture,
				L"#{0} | เวลา {1} — ไม่สามารถเปิดไฟล์ภาพหลักฐานได้",
				rowIdx + 1, timeText);
			return;
		}

		ReplacePictureBoxImage(this->picEvidence, MatToBitmap(img));
		m_displayedEvidenceIndex = rowIdx;
		m_displayedEvidencePath = imgPath;
		System::String^ fileName = System::IO::Path::GetFileName(imgPath);
		this->lblEvidenceInfo->Text = System::String::Format(
			System::Globalization::CultureInfo::InvariantCulture,
			L"#{0} | {1} | {2} | คนในโซน {3} | คะแนน {4:F2} | {5}",
			rowIdx + 1, timeText, statusText, ev.peopleInZone, ev.score, fileName);
	}

	void AlertLogForm::UpdateStatisticsAndChart() {
		const std::vector<AlertEvent> events = AlertSystem::getEventsSnapshot();
		const auto history = AlertSystem::getPeopleHistory();
		m_lastHistoryVersion = AlertSystem::getHistoryVersion();

		const int alertCount = AlertSystem::getTotalAlertCount(events);
		const int maxPeople = AlertSystem::getMaxPeopleInZone(events);

		this->lblStatsSummary->Text = System::String::Format(
			L"แจ้งเตือนวันนี้: {0} ครั้ง  ·  คนในโซนสูงสุด: {1}",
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
		if (m_form2 != nullptr && !m_form2->IsDisposed && m_form2->Owner == this) {
			m_form2->Close();
		}
		m_form2 = nullptr;
	}

	System::Void AlertLogForm::dgvAlerts_SelectionChanged(System::Object^, System::EventArgs^) {
		if (m_isUpdatingGrid) {
			return;
		}
		UpdateSelectedEvidence();
	}

	System::Void AlertLogForm::btnOpenForm2_Click(System::Object^, System::EventArgs^) {
		EnsureAudioBridgeRegistered();

		// Reuse any already-open UniformSetupForm (including one launched from MonitorForm)
		// to prevent duplicate Form 2 instances competing for the webcam or overwriting settings.
		UniformSetupForm^ existingForm2 = nullptr;
		for each (System::Windows::Forms::Form^ openForm in System::Windows::Forms::Application::OpenForms) {
			UniformSetupForm^ candidate = dynamic_cast<UniformSetupForm^>(openForm);
			if (candidate != nullptr && !candidate->IsDisposed) {
				existingForm2 = candidate;
				break;
			}
		}

		if (existingForm2 != nullptr) {
			if (existingForm2->WindowState == FormWindowState::Minimized) {
				existingForm2->WindowState = FormWindowState::Normal;
			}
			existingForm2->BringToFront();
			existingForm2->Activate();
			return;
		}

		m_form2 = gcnew UniformSetupForm();
		m_form2->StartPosition = FormStartPosition::Manual;
		m_form2->Location = System::Drawing::Point(
			std::max(0, this->Location.X + 40),
			std::max(0, this->Location.Y + 40));
		m_form2->Show(this);
	}

	System::Void AlertLogForm::btnExportCsv_Click(System::Object^, System::EventArgs^) {
		const std::vector<AlertEvent> eventsSnapshot = AlertSystem::getEventsSnapshot();
		if (eventsSnapshot.empty()) {
			MessageBox::Show(
				L"ยังไม่มีรายการแจ้งเตือนสำหรับส่งออก CSV",
				L"ส่งออก CSV",
				MessageBoxButtons::OK,
				MessageBoxIcon::Information);
			return;
		}

		this->saveCsvDialog->FileName = System::String::Format(
			System::Globalization::CultureInfo::InvariantCulture,
			L"alert_log_{0}.csv",
			System::DateTime::Now.ToString(L"yyyyMMdd_HHmmss", System::Globalization::CultureInfo::InvariantCulture));

		if (this->saveCsvDialog->ShowDialog(this) != System::Windows::Forms::DialogResult::OK) {
			return;
		}

		const std::string targetPath = ImageUtils::ManagedToUtf8(this->saveCsvDialog->FileName);
		if (AlertSystem::exportEventsToCsv(targetPath, eventsSnapshot)) {
			MessageBox::Show(
				System::String::Format(
					L"ส่งออกข้อมูล {0} รายการเรียบร้อยแล้ว\n{1}",
					eventsSnapshot.size(), this->saveCsvDialog->FileName),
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
		if (AlertSystem::getEventCount() == 0 && AlertSystem::getPeopleHistory().empty()) {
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

		AlertSystem::clearAllLogs();
		m_displayedEvidenceIndex = -1;
		m_displayedEvidencePath = nullptr;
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
		const AlertSystem::LiveZoneStatus live = AlertSystem::getLiveZoneStatus();
		if (currentHasRef != m_lastHasRef ||
			std::abs(currentThreshold - m_lastThreshold) > 1e-6 ||
			live.peopleInZone != m_lastLivePeople ||
			live.hasViolation != m_lastLiveViolation) {
			UpdateHeaderBanner();
		}

		const int currentEvents = static_cast<int>(AlertSystem::getEventCount());
		const unsigned long long currentEventsVersion = AlertSystem::getEventsVersion();
		const unsigned long long currentHistoryVersion = AlertSystem::getHistoryVersion();

		if (currentEvents != m_lastEventCount || currentEventsVersion != m_lastEventsVersion) {
			const bool wasAtLatest = (m_lastEventCount == 0) ||
				(this->dgvAlerts->SelectedRows->Count > 0 &&
					this->dgvAlerts->SelectedRows[0]->Index == m_lastEventCount - 1);
			RefreshLog(wasAtLatest);
		}
		else if (currentHistoryVersion != m_lastHistoryVersion) {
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
