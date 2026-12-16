#include "AlertSystem.h"
#include "AppState.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

namespace AlertSystem {

	// =========================================================================
	// 1. Internal State & Unicode Path / Time Utilities
	// =========================================================================
	namespace {
		std::mutex g_mutex;
		int g_consecutiveBadFrames = 0;
		int g_consecutiveZoneFrames = 0;
		bool g_soundEnabled = true;
		bool g_alertOnZoneEntry = true;
		double g_cooldownSeconds = 2.0;
		bool g_hasLastAlertTime = false;
		std::chrono::steady_clock::time_point g_lastAlertTime;
		bool g_hasLastSampleTime = false;
		std::chrono::steady_clock::time_point g_lastSampleTime;
		int g_lastSamplePeople = -1;
		int g_livePeopleInZone = 0;
		bool g_liveHasViolation = false;
		std::string g_evidenceDir = "alerts";
		bool g_evidenceDirCustom = false;
		AlertSoundCallback g_soundCallback = nullptr;
		AlertEventCallback g_eventAddedCallback = nullptr;
		std::vector<PeopleSample> g_peopleHistory;
		std::vector<AlertKind> g_eventKinds;
		std::uint64_t g_historyVersion = 0;
		std::uint64_t g_eventsVersion = 0;
		int g_maxPeopleObserved = 0;
		int g_simCounter = 0;

		constexpr size_t kMaxHistoryPoints = 120;

		std::string wideToUtf8(const std::wstring& wide) {
			if (wide.empty()) {
				return std::string();
			}
			const int needed = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
			if (needed <= 0) {
				return std::string();
			}
			std::string utf8(static_cast<size_t>(needed), '\0');
			WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), &utf8[0], needed, nullptr, nullptr);
			return utf8;
		}

		std::string getDefaultEvidenceDirUtf8() {
			std::wstring modulePath(MAX_PATH, L'\0');
			for (;;) {
				const DWORD len = GetModuleFileNameW(nullptr, &modulePath[0], static_cast<DWORD>(modulePath.size()));
				if (len == 0) {
					return "alerts";
				}
				if (len < modulePath.size() - 1) {
					modulePath.resize(len);
					break;
				}
				if (modulePath.size() >= 32768) {
					return "alerts";
				}
				modulePath.resize(modulePath.size() * 2, L'\0');
			}
			const size_t slashPos = modulePath.find_last_of(L"\\/");
			if (slashPos == std::wstring::npos) {
				return "alerts";
			}
			std::wstring dir = modulePath.substr(0, slashPos) + L"\\alerts";
			return wideToUtf8(dir);
		}

		std::string resolveEvidenceDirLocked() {
			return g_evidenceDirCustom ? g_evidenceDir : getDefaultEvidenceDirUtf8();
		}

		struct ScopedCooldownOverride {
			double previous = 0.0;
			explicit ScopedCooldownOverride(double tempSeconds) {
				previous = getCooldownSeconds();
				setCooldownSeconds(tempSeconds);
			}
			~ScopedCooldownOverride() {
				setCooldownSeconds(previous);
			}
			ScopedCooldownOverride(const ScopedCooldownOverride&) = delete;
			ScopedCooldownOverride& operator=(const ScopedCooldownOverride&) = delete;
		};

		std::wstring utf8ToWide(const std::string& utf8) {
			if (utf8.empty()) {
				return std::wstring();
			}
			const int needed = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
			if (needed <= 0) {
				return std::wstring();
			}
			std::wstring wide(static_cast<size_t>(needed), L'\0');
			MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), &wide[0], needed);
			return wide;
		}

		bool ensureDirectoryRecursive(const std::wstring& dirPath) {
			if (dirPath.empty()) {
				return false;
			}
			DWORD attr = GetFileAttributesW(dirPath.c_str());
			if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0) {
				return true;
			}

			size_t pos = 0;
			// Skip drive prefix like "C:\"
			if (dirPath.size() >= 3 && dirPath[1] == L':' && (dirPath[2] == L'\\' || dirPath[2] == L'/')) {
				pos = 3;
			}
			while (pos <= dirPath.size()) {
				size_t nextSlash = dirPath.find_first_of(L"\\/", pos);
				std::wstring sub = (nextSlash == std::wstring::npos) ? dirPath : dirPath.substr(0, nextSlash);
				if (!sub.empty()) {
					DWORD subAttr = GetFileAttributesW(sub.c_str());
					if (subAttr == INVALID_FILE_ATTRIBUTES) {
						CreateDirectoryW(sub.c_str(), nullptr);
					}
				}
				if (nextSlash == std::wstring::npos) {
					break;
				}
				pos = nextSlash + 1;
			}

			attr = GetFileAttributesW(dirPath.c_str());
			return (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0);
		}

		bool writeBinaryFileUtf8Path(const std::string& filePathUtf8, const void* data, size_t sizeBytes) {
			std::wstring widePath = utf8ToWide(filePathUtf8);
			if (widePath.empty()) {
				return false;
			}

			const size_t slashPos = widePath.find_last_of(L"\\/");
			if (slashPos != std::wstring::npos) {
				std::wstring parentDir = widePath.substr(0, slashPos);
				if (!parentDir.empty()) {
					ensureDirectoryRecursive(parentDir);
				}
			}

			FILE* fp = nullptr;
			if (_wfopen_s(&fp, widePath.c_str(), L"wb") != 0 || fp == nullptr) {
				return false;
			}

			bool ok = true;
			if (sizeBytes > 0) {
				ok = (std::fwrite(data, 1, sizeBytes, fp) == sizeBytes);
			}
			std::fclose(fp);
			return ok;
		}

		void getCurrentLocalTimeStrings(std::string& outDisplayHms, std::string& outDisplayFull, std::string& outFileStamp) {
			SYSTEMTIME st{};
			GetLocalTime(&st);

			char hmsBuf[32];
			std::snprintf(hmsBuf, sizeof(hmsBuf), "%02u:%02u:%02u", st.wHour, st.wMinute, st.wSecond);
			outDisplayHms = hmsBuf;

			char fullBuf[64];
			std::snprintf(fullBuf, sizeof(fullBuf), "%04u-%02u-%02u %02u:%02u:%02u",
				st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
			outDisplayFull = fullBuf;

			char fileBuf[64];
			std::snprintf(fileBuf, sizeof(fileBuf), "%04u%02u%02u_%02u%02u%02u_%03u",
				st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
			outFileStamp = fileBuf;
		}

		std::string joinPathUtf8(const std::string& dir, const std::string& filename) {
			if (dir.empty()) {
				return filename;
			}
			const char last = dir.back();
			if (last == '\\' || last == '/') {
				return dir + filename;
			}
			return dir + "\\" + filename;
		}

		std::string escapeCsvField(const std::string& field) {
			bool needsQuotes = false;
			for (char c : field) {
				if (c == ',' || c == '"' || c == '\n' || c == '\r') {
					needsQuotes = true;
					break;
				}
			}
			if (!needsQuotes) {
				return field;
			}
			std::string escaped;
			escaped.reserve(field.size() + 4);
			escaped.push_back('"');
			for (char c : field) {
				if (c == '"') {
					escaped.push_back('"');
				}
				escaped.push_back(c);
			}
			escaped.push_back('"');
			return escaped;
		}

		void appendSampleLocked(const std::string& timeStr, int peopleInZone, bool isAlert) {
			const int clampedPeople = std::max(0, peopleInZone);
			if (clampedPeople > g_maxPeopleObserved) {
				g_maxPeopleObserved = clampedPeople;
			}
			g_peopleHistory.push_back(PeopleSample{ timeStr, clampedPeople, isAlert });
			if (g_peopleHistory.size() > kMaxHistoryPoints) {
				g_peopleHistory.erase(g_peopleHistory.begin(),
					g_peopleHistory.begin() + static_cast<ptrdiff_t>(g_peopleHistory.size() - kMaxHistoryPoints));
			}
			++g_historyVersion;
		}

	} // namespace

	// =========================================================================
	// 2. Configuration & Runtime State Accessors
	// =========================================================================
	void resetState() {
		std::lock_guard<std::mutex> lock(g_mutex);
		g_consecutiveBadFrames = 0;
		g_consecutiveZoneFrames = 0;
		g_hasLastAlertTime = false;
		g_hasLastSampleTime = false;
		g_lastSamplePeople = -1;
		g_livePeopleInZone = 0;
		g_liveHasViolation = false;
		g_peopleHistory.clear();
		g_maxPeopleObserved = 0;
		++g_historyVersion;
	}

	int getConsecutiveBadFrames() {
		std::lock_guard<std::mutex> lock(g_mutex);
		return g_consecutiveBadFrames;
	}

	void setSoundEnabled(bool enabled) {
		std::lock_guard<std::mutex> lock(g_mutex);
		g_soundEnabled = enabled;
	}

	bool isSoundEnabled() {
		std::lock_guard<std::mutex> lock(g_mutex);
		return g_soundEnabled;
	}

	void setAlertOnZoneEntry(bool enabled) {
		std::lock_guard<std::mutex> lock(g_mutex);
		g_alertOnZoneEntry = enabled;
		if (!enabled) {
			g_consecutiveZoneFrames = 0;
		}
	}

	bool isAlertOnZoneEntryEnabled() {
		std::lock_guard<std::mutex> lock(g_mutex);
		return g_alertOnZoneEntry;
	}

	void setCooldownSeconds(double seconds) {
		std::lock_guard<std::mutex> lock(g_mutex);
		g_cooldownSeconds = std::max(0.0, seconds);
	}

	double getCooldownSeconds() {
		std::lock_guard<std::mutex> lock(g_mutex);
		return g_cooldownSeconds;
	}

	void setEvidenceDirectory(const std::string& dirUtf8) {
		std::lock_guard<std::mutex> lock(g_mutex);
		if (dirUtf8.empty()) {
			g_evidenceDir = "alerts";
			g_evidenceDirCustom = false;
		}
		else {
			g_evidenceDir = dirUtf8;
			g_evidenceDirCustom = true;
		}
	}

	std::string getEvidenceDirectory() {
		std::lock_guard<std::mutex> lock(g_mutex);
		return resolveEvidenceDirLocked();
	}

	void setSoundCallback(AlertSoundCallback cb) {
		std::lock_guard<std::mutex> lock(g_mutex);
		g_soundCallback = cb;
	}

	void setEventAddedCallback(AlertEventCallback cb) {
		std::lock_guard<std::mutex> lock(g_mutex);
		g_eventAddedCallback = cb;
	}

	// =========================================================================
	// 3. Timeline & Statistics
	// =========================================================================
	void recordPeopleSample(const std::string& timeStr, int peopleInZone, bool isAlert) {
		std::lock_guard<std::mutex> lock(g_mutex);
		appendSampleLocked(timeStr, peopleInZone, isAlert);
	}

	std::vector<PeopleSample> getPeopleHistory() {
		std::lock_guard<std::mutex> lock(g_mutex);
		return g_peopleHistory;
	}

	std::uint64_t getHistoryVersion() {
		std::lock_guard<std::mutex> lock(g_mutex);
		return g_historyVersion;
	}

	std::uint64_t getEventsVersion() {
		std::lock_guard<std::mutex> lock(g_mutex);
		return g_eventsVersion;
	}

	std::vector<AlertEvent> getEventsSnapshot() {
		std::lock_guard<std::mutex> lock(g_mutex);
		return AppState::get().events;
	}

	std::vector<AlertKind> getEventKindsSnapshot() {
		std::lock_guard<std::mutex> lock(g_mutex);
		const size_t total = AppState::get().events.size();
		std::vector<AlertKind> result(total, AlertKind::WrongUniformInZone);
		const size_t count = std::min(total, g_eventKinds.size());
		for (size_t i = 0; i < count; ++i) {
			result[i] = g_eventKinds[i];
		}
		return result;
	}

	AlertKind getEventKindAt(std::size_t index) {
		std::lock_guard<std::mutex> lock(g_mutex);
		if (index < g_eventKinds.size()) {
			return g_eventKinds[index];
		}
		return AlertKind::WrongUniformInZone;
	}

	LiveZoneStatus getLiveZoneStatus() {
		std::lock_guard<std::mutex> lock(g_mutex);
		return LiveZoneStatus{ g_livePeopleInZone, g_liveHasViolation };
	}

	std::size_t getEventCount() {
		std::lock_guard<std::mutex> lock(g_mutex);
		return AppState::get().events.size();
	}

	void clearAllLogs() {
		std::lock_guard<std::mutex> lock(g_mutex);
		AppState::get().events.clear();
		g_eventKinds.clear();
		g_consecutiveBadFrames = 0;
		g_consecutiveZoneFrames = 0;
		g_hasLastAlertTime = false;
		g_hasLastSampleTime = false;
		g_lastSamplePeople = -1;
		g_livePeopleInZone = 0;
		g_liveHasViolation = false;
		g_peopleHistory.clear();
		g_maxPeopleObserved = 0;
		++g_historyVersion;
		++g_eventsVersion;
	}

	int getMaxPeopleInZone(const std::vector<AlertEvent>& events) {
		int maxPeople = 0;
		{
			std::lock_guard<std::mutex> lock(g_mutex);
			maxPeople = g_maxPeopleObserved;
		}
		for (const auto& ev : events) {
			if (ev.peopleInZone > maxPeople) {
				maxPeople = ev.peopleInZone;
			}
		}
		return maxPeople;
	}

	int getTotalAlertCount(const std::vector<AlertEvent>& events) {
		return static_cast<int>(events.size());
	}

	// =========================================================================
	// 4. Evidence Image Saving & CSV Export
	// =========================================================================
	bool saveEvidenceImage(const cv::Mat& frame,
		const std::string& filePathUtf8,
		const std::string& timestampText,
		int peopleInZone,
		double score,
		AlertKind kind) {
		if (frame.empty() || filePathUtf8.empty()) {
			return false;
		}

		try {
			cv::Mat frame8u;
			if (frame.depth() == CV_8U) {
				frame8u = frame;
			}
			else if (frame.depth() == CV_32F || frame.depth() == CV_64F) {
				double minVal = 0.0;
				double maxVal = 0.0;
				cv::minMaxLoc(frame.reshape(1), &minVal, &maxVal);
				const double scale = (maxVal <= 1.0 && minVal >= 0.0) ? 255.0 : 1.0;
				frame.convertTo(frame8u, CV_8U, scale);
			}
			else {
				frame.convertTo(frame8u, CV_8U);
			}

			cv::Mat annotated;
			if (frame8u.channels() == 3) {
				annotated = frame8u.clone();
			}
			else if (frame8u.channels() == 4) {
				cv::cvtColor(frame8u, annotated, cv::COLOR_BGRA2BGR);
			}
			else if (frame8u.channels() == 1) {
				cv::cvtColor(frame8u, annotated, cv::COLOR_GRAY2BGR);
			}
			else {
				return false;
			}

			// Stamp a clean dark timestamp & metadata bar at the bottom of the evidence image
			const int barH = std::max(28, std::min(44, annotated.rows / 12));
			cv::Rect barRect(0, std::max(0, annotated.rows - barH), annotated.cols, std::min(barH, annotated.rows));
			cv::Mat roi = annotated(barRect);
			cv::Mat overlay(roi.size(), roi.type(), cv::Scalar(22, 24, 34));
			cv::addWeighted(overlay, 0.78, roi, 0.22, 0.0, roi);

			// Accent bar on the left edge of the banner (red = wrong uniform in zone, amber = danger zone entry)
			const cv::Scalar accentColor = (kind == AlertKind::EnteredDangerZone)
				? cv::Scalar(11, 158, 245)
				: cv::Scalar(50, 50, 225);
			cv::rectangle(annotated,
				cv::Rect(0, barRect.y, std::min(6, annotated.cols), barRect.height),
				accentColor, cv::FILLED);

			char caption[180];
			if (kind == AlertKind::EnteredDangerZone) {
				std::snprintf(caption, sizeof(caption), "DANGER ZONE  %s  |  In Zone: %d  |  Score: %.2f",
					timestampText.c_str(), peopleInZone, score);
			}
			else {
				std::snprintf(caption, sizeof(caption), "DANGER ZONE ALERT  %s  |  In Zone: %d  |  Score: %.2f",
					timestampText.c_str(), peopleInZone, score);
			}

			const double fontScale = (annotated.cols >= 640) ? 0.52 : 0.42;
			const int textY = barRect.y + (barRect.height + 10) / 2;
			cv::putText(annotated, caption, cv::Point(14, std::min(annotated.rows - 6, textY)),
				cv::FONT_HERSHEY_SIMPLEX, fontScale, cv::Scalar(245, 247, 250), 1, cv::LINE_AA);

			std::vector<uchar> encoded;
			const std::vector<int> params = { cv::IMWRITE_JPEG_QUALITY, 92 };
			if (!cv::imencode(".jpg", annotated, encoded, params) || encoded.empty()) {
				return false;
			}

			return writeBinaryFileUtf8Path(filePathUtf8, encoded.data(), encoded.size());
		}
		catch (const cv::Exception&) {
			return false;
		}
	}

	bool exportEventsToCsv(const std::string& filePathUtf8, const std::vector<AlertEvent>& events) {
		if (filePathUtf8.empty()) {
			return false;
		}

		// UTF-8 BOM + Thai headers for clean display in Microsoft Excel
		// Headers: #,เวลา,คนในโซน,คะแนน,สถานะ,ภาพหลักฐาน
		const std::string kStatusWrongUtf8 = u8"อยู่ในโซนอันตราย (ใส่ผิด)";
		const std::string kStatusZoneEntryUtf8 = u8"อยู่ในโซนอันตราย";
		const std::vector<AlertKind> kinds = getEventKindsSnapshot();

		std::ostringstream oss;
		oss << "\xEF\xBB\xBF";
		oss << u8"#,เวลา,คนในโซน,คะแนน,สถานะ,ภาพหลักฐาน\r\n";

		for (size_t i = 0; i < events.size(); ++i) {
			const AlertEvent& ev = events[i];
			const AlertKind kind = (i < kinds.size()) ? kinds[i] : AlertKind::WrongUniformInZone;
			const std::string& statusStr = (kind == AlertKind::EnteredDangerZone)
				? kStatusZoneEntryUtf8
				: kStatusWrongUtf8;
			char scoreBuf[32];
			std::snprintf(scoreBuf, sizeof(scoreBuf), "%.2f", ev.score);

			oss << (i + 1) << ","
				<< escapeCsvField(ev.time) << ","
				<< ev.peopleInZone << ","
				<< scoreBuf << ","
				<< statusStr << ","
				<< escapeCsvField(ev.imagePath) << "\r\n";
		}

		const std::string content = oss.str();
		return writeBinaryFileUtf8Path(filePathUtf8, content.data(), content.size());
	}

	// =========================================================================
	// 5. Statistics Line Chart Rendering
	// =========================================================================
	cv::Mat renderStatsChart(const std::vector<PeopleSample>& history,
		const std::vector<AlertEvent>& events,
		int width,
		int height) {
		const int W = std::max(320, width);
		const int H = std::max(140, height);
		cv::Mat canvas(H, W, CV_8UC3, cv::Scalar(252, 253, 255));
		cv::rectangle(canvas, cv::Rect(0, 0, W - 1, H - 1), cv::Scalar(222, 226, 234), 1);

		// Build points from timeline history if available; otherwise fall back to AlertEvent list
		std::vector<PeopleSample> points = history;
		if (points.empty() && !events.empty()) {
			points.reserve(events.size());
			for (const auto& ev : events) {
				points.push_back(PeopleSample{ ev.time, ev.peopleInZone, true });
			}
		}

		const int leftMargin = 38;
		const int rightMargin = 16;
		const int topMargin = 24;
		const int bottomMargin = 26;
		const int plotW = std::max(60, W - leftMargin - rightMargin);
		const int plotH = std::max(40, H - topMargin - bottomMargin);
		const cv::Rect plotRect(leftMargin, topMargin, plotW, plotH);

		// Chart title (ASCII for cv::putText clarity)
		cv::putText(canvas, "People in Zone Over Time", cv::Point(leftMargin, 16),
			cv::FONT_HERSHEY_SIMPLEX, 0.42, cv::Scalar(75, 85, 99), 1, cv::LINE_AA);

		// Plot area background
		cv::rectangle(canvas, plotRect, cv::Scalar(255, 255, 255), cv::FILLED);
		cv::rectangle(canvas, plotRect, cv::Scalar(228, 232, 240), 1);

		if (points.empty()) {
			// Subtle grid
			for (int g = 1; g <= 3; ++g) {
				const int gy = topMargin + (plotH * g) / 4;
				cv::line(canvas, cv::Point(leftMargin + 1, gy), cv::Point(leftMargin + plotW - 1, gy),
					cv::Scalar(242, 244, 248), 1);
			}
			cv::putText(canvas, "Waiting for monitoring data...",
				cv::Point(leftMargin + std::max(12, plotW / 2 - 96), topMargin + plotH / 2 + 4),
				cv::FONT_HERSHEY_SIMPLEX, 0.44, cv::Scalar(140, 148, 162), 1, cv::LINE_AA);
			return canvas;
		}

		int maxY = 1;
		for (const auto& pt : points) {
			if (pt.peopleInZone > maxY) {
				maxY = pt.peopleInZone;
			}
		}
		// Give comfortable headroom above peak
		const int yAxisMax = std::max(3, maxY + 1);
		const int gridSteps = std::min(yAxisMax, 4);

		// Horizontal grid lines & Y-axis labels
		for (int s = 0; s <= gridSteps; ++s) {
			const double frac = static_cast<double>(s) / static_cast<double>(gridSteps);
			const int val = static_cast<int>(std::lround(frac * yAxisMax));
			const int gy = topMargin + plotH - static_cast<int>(std::lround(frac * plotH));

			if (s > 0 && s < gridSteps) {
				cv::line(canvas, cv::Point(leftMargin + 1, gy), cv::Point(leftMargin + plotW - 1, gy),
					cv::Scalar(240, 243, 248), 1);
			}
			char yBuf[16];
			std::snprintf(yBuf, sizeof(yBuf), "%d", val);
			cv::putText(canvas, yBuf, cv::Point(10, gy + 4),
				cv::FONT_HERSHEY_SIMPLEX, 0.36, cv::Scalar(105, 114, 128), 1, cv::LINE_AA);
		}

		// Compute screen coordinates for each point
		std::vector<cv::Point> polyPts;
		polyPts.reserve(points.size());
		const size_t n = points.size();
		for (size_t i = 0; i < n; ++i) {
			const double xFrac = (n == 1) ? 0.5 : static_cast<double>(i) / static_cast<double>(n - 1);
			const double yFrac = std::clamp(static_cast<double>(points[i].peopleInZone) / static_cast<double>(yAxisMax), 0.0, 1.0);
			const int px = leftMargin + 4 + static_cast<int>(std::lround(xFrac * (plotW - 8)));
			const int py = topMargin + plotH - 2 - static_cast<int>(std::lround(yFrac * (plotH - 6)));
			polyPts.emplace_back(px, py);
		}

		// Soft rose area fill under the line
		if (polyPts.size() >= 2) {
			std::vector<cv::Point> areaPoly = polyPts;
			areaPoly.emplace_back(polyPts.back().x, topMargin + plotH - 1);
			areaPoly.emplace_back(polyPts.front().x, topMargin + plotH - 1);

			cv::Mat overlay = canvas.clone();
			cv::fillPoly(overlay, std::vector<std::vector<cv::Point>>{ areaPoly }, cv::Scalar(205, 175, 245));
			cv::addWeighted(overlay, 0.28, canvas, 0.72, 0.0, canvas);

			// Rose/crimson line matching wireframe aesthetic
			for (size_t i = 1; i < polyPts.size(); ++i) {
				cv::line(canvas, polyPts[i - 1], polyPts[i], cv::Scalar(98, 56, 208), 2, cv::LINE_AA);
			}
		}

		// Draw point markers (larger red dot for alert points)
		for (size_t i = 0; i < polyPts.size(); ++i) {
			if (points[i].isAlert) {
				cv::circle(canvas, polyPts[i], 4, cv::Scalar(48, 48, 220), cv::FILLED, cv::LINE_AA);
				cv::circle(canvas, polyPts[i], 4, cv::Scalar(255, 255, 255), 1, cv::LINE_AA);
			}
			else if (polyPts.size() <= 24) {
				cv::circle(canvas, polyPts[i], 3, cv::Scalar(120, 75, 210), cv::FILLED, cv::LINE_AA);
			}
		}

		// X-axis time labels (first, middle, last)
		auto drawTimeTick = [&](size_t idx, int alignMode) {
			if (idx >= points.size() || points[idx].time.empty()) return;
			const std::string& label = points[idx].time;
			int baseline = 0;
			const cv::Size textSz = cv::getTextSize(label, cv::FONT_HERSHEY_SIMPLEX, 0.34, 1, &baseline);
			int tx = polyPts[idx].x;
			if (alignMode == 0) {
				tx = std::max(leftMargin, tx - textSz.width / 2);
			}
			else if (alignMode < 0) {
				tx = leftMargin;
			}
			else {
				tx = std::min(W - rightMargin - textSz.width, tx - textSz.width / 2);
			}
			cv::putText(canvas, label, cv::Point(tx, H - 8),
				cv::FONT_HERSHEY_SIMPLEX, 0.34, cv::Scalar(105, 114, 128), 1, cv::LINE_AA);
		};

		if (n == 1) {
			drawTimeTick(0, 0);
		}
		else if (n == 2) {
			drawTimeTick(0, -1);
			drawTimeTick(1, 1);
		}
		else {
			drawTimeTick(0, -1);
			drawTimeTick(n / 2, 0);
			drawTimeTick(n - 1, 1);
		}

		// Small legend on top right
		cv::circle(canvas, cv::Point(W - 68, 12), 3, cv::Scalar(48, 48, 220), cv::FILLED, cv::LINE_AA);
		cv::putText(canvas, "Alert", cv::Point(W - 60, 16),
			cv::FONT_HERSHEY_SIMPLEX, 0.36, cv::Scalar(160, 40, 60), 1, cv::LINE_AA);

		return canvas;
	}

	// =========================================================================
	// 6. Standalone Demo Trigger
	// =========================================================================
	bool triggerSimulatedAlert() {
		int idx = 0;
		{
			std::lock_guard<std::mutex> lock(g_mutex);
			idx = ++g_simCounter;
		}

		// Build a realistic 640x400 synthetic monitoring frame showing a restricted zone & wrong uniform
		cv::Mat frame(400, 640, CV_8UC3, cv::Scalar(232, 236, 242));

		// Subtle floor/wall background split
		cv::rectangle(frame, cv::Rect(0, 0, 640, 175), cv::Scalar(218, 224, 232), cv::FILLED);
		cv::line(frame, cv::Point(0, 175), cv::Point(640, 175), cv::Scalar(185, 192, 204), 2);

		// Draw restricted zone polygon
		const std::vector<cv::Point> zonePoly = {
			cv::Point(190, 145), cv::Point(545, 145), cv::Point(585, 365), cv::Point(150, 365)
		};
		cv::Mat zoneOverlay = frame.clone();
		cv::fillPoly(zoneOverlay, std::vector<std::vector<cv::Point>>{ zonePoly }, cv::Scalar(215, 215, 250));
		cv::addWeighted(zoneOverlay, 0.35, frame, 0.65, 0.0, frame);
		cv::polylines(frame, zonePoly, true, cv::Scalar(50, 50, 220), 2, cv::LINE_AA);
		cv::putText(frame, "RESTRICTED ZONE", cv::Point(200, 136),
			cv::FONT_HERSHEY_SIMPLEX, 0.52, cv::Scalar(45, 45, 200), 2, cv::LINE_AA);

		// Vary number of people (1..3) and score (0.24..0.44) for vivid testing
		const int peopleInZone = 1 + ((idx - 1) % 3);
		const double badScore = 0.24 + 0.05 * ((idx - 1) % 5);

		std::vector<PersonResult> results;

		// Authorized person(s) in zone wearing blue uniform
		for (int p = 0; p < peopleInZone - 1; ++p) {
			const int px = 215 + p * 95;
			cv::Rect box(px, 165, 76, 175);
			// Simple silhouette (head + blue shirt + dark trousers)
			cv::circle(frame, cv::Point(px + 38, 185), 16, cv::Scalar(180, 195, 215), cv::FILLED, cv::LINE_AA);
			cv::rectangle(frame, cv::Rect(px + 14, 204, 48, 66), cv::Scalar(185, 95, 35), cv::FILLED);
			cv::rectangle(frame, cv::Rect(px + 18, 270, 40, 66), cv::Scalar(70, 74, 82), cv::FILLED);

			cv::rectangle(frame, box, cv::Scalar(45, 165, 65), 2);
			cv::putText(frame, "OK 0.84", cv::Point(px, 158),
				cv::FONT_HERSHEY_SIMPLEX, 0.45, cv::Scalar(30, 135, 50), 1, cv::LINE_AA);

			PersonResult pr;
			pr.box = box;
			pr.foot = cv::Point(box.x + box.width / 2, box.y + box.height);
			pr.inZone = true;
			pr.uniformOk = true;
			pr.score = 0.84;
			results.push_back(pr);
		}

		// Violator wearing red/orange shirt inside zone
		{
			const int vx = 420;
			cv::Rect vbox(vx, 160, 82, 185);
			cv::circle(frame, cv::Point(vx + 41, 182), 17, cv::Scalar(175, 190, 215), cv::FILLED, cv::LINE_AA);
			const cv::Scalar badShirtColor = (idx % 2 == 0) ? cv::Scalar(40, 125, 235) : cv::Scalar(45, 55, 215);
			cv::rectangle(frame, cv::Rect(vx + 14, 202, 54, 72), badShirtColor, cv::FILLED);
			cv::rectangle(frame, cv::Rect(vx + 20, 274, 42, 68), cv::Scalar(65, 68, 76), cv::FILLED);

			cv::rectangle(frame, vbox, cv::Scalar(40, 40, 225), 2);
			char lbl[32];
			std::snprintf(lbl, sizeof(lbl), "ALERT %.2f", badScore);
			cv::putText(frame, lbl, cv::Point(vx, 152),
				cv::FONT_HERSHEY_SIMPLEX, 0.48, cv::Scalar(35, 35, 215), 2, cv::LINE_AA);

			PersonResult pr;
			pr.box = vbox;
			pr.foot = cv::Point(vbox.x + vbox.width / 2, vbox.y + vbox.height);
			pr.inZone = true;
			pr.uniformOk = false;
			pr.score = badScore;
			results.push_back(pr);
		}

		// Temporarily bypass cooldown so manual demo button triggers reliably on every click
		ScopedCooldownOverride cooldownGuard(0.0);
		const size_t beforeCount = getEventCount();
		const int requiredFrames = std::max(1, AppState::get().alertFrames);

		// Reset bad-frame counter first so we cleanly test the full N consecutive frames
		{
			std::lock_guard<std::mutex> lock(g_mutex);
			g_consecutiveBadFrames = 0;
		}
		for (int f = 0; f < requiredFrames; ++f) {
			raiseAlert(frame, results);
		}

		return getEventCount() > beforeCount;
	}

} // namespace AlertSystem

// =============================================================================
// 7. Shared Team Interface Deliverable (declared in AppState.h — Member 3)
// =============================================================================
void raiseAlert(const cv::Mat& frame, const std::vector<PersonResult>& results) {
	int peopleInZoneCount = 0;
	bool hasViolation = false;
	double worstViolationScore = 1.0;
	double minInZoneScore = 1.0;
	bool hasInZoneScore = false;

	for (const auto& person : results) {
		if (person.inZone) {
			++peopleInZoneCount;
			if (!hasInZoneScore || person.score < minInZoneScore) {
				minInZoneScore = person.score;
				hasInZoneScore = true;
			}
			if (!person.uniformOk) {
				hasViolation = true;
				if (person.score < worstViolationScore) {
					worstViolationScore = person.score;
				}
			}
		}
	}

	const auto nowSteady = std::chrono::steady_clock::now();
	std::string hmsStr, fullStr, fileStamp;
	AlertSystem::getCurrentLocalTimeStrings(hmsStr, fullStr, fileStamp);

	const int requiredFrames = std::max(1, AppState::get().alertFrames);

	bool shouldTriggerAlert = false;
	AlertSystem::AlertKind triggeredKind = AlertSystem::AlertKind::WrongUniformInZone;
	bool soundEnabled = false;
	AlertSystem::AlertSoundCallback soundCb = nullptr;
	AlertSystem::AlertEventCallback eventCb = nullptr;
	std::string evidenceDir;

	{
		std::lock_guard<std::mutex> lock(AlertSystem::g_mutex);

		AlertSystem::g_livePeopleInZone = peopleInZoneCount;
		AlertSystem::g_liveHasViolation = hasViolation;

		// Track people-in-zone timeline periodically or whenever count changes
		bool shouldSample = false;
		if (!AlertSystem::g_hasLastSampleTime) {
			shouldSample = true;
		}
		else {
			const double elapsedSample = std::chrono::duration<double>(nowSteady - AlertSystem::g_lastSampleTime).count();
			if (elapsedSample >= 1.0 || peopleInZoneCount != AlertSystem::g_lastSamplePeople) {
				shouldSample = true;
			}
		}

		auto isCooldownReady = [&]() {
			if (!AlertSystem::g_hasLastAlertTime || AlertSystem::g_cooldownSeconds <= 0.0) {
				return true;
			}
			const double elapsedAlert = std::chrono::duration<double>(nowSteady - AlertSystem::g_lastAlertTime).count();
			return (elapsedAlert >= AlertSystem::g_cooldownSeconds);
		};

		if (hasViolation) {
			++AlertSystem::g_consecutiveBadFrames;
			++AlertSystem::g_consecutiveZoneFrames;
			if (AlertSystem::g_consecutiveBadFrames >= requiredFrames && isCooldownReady()) {
				shouldTriggerAlert = true;
				triggeredKind = AlertSystem::AlertKind::WrongUniformInZone;
				AlertSystem::g_consecutiveBadFrames = 0;
				AlertSystem::g_consecutiveZoneFrames = 0;
				AlertSystem::g_lastAlertTime = nowSteady;
				AlertSystem::g_hasLastAlertTime = true;
				soundEnabled = AlertSystem::g_soundEnabled;
				soundCb = AlertSystem::g_soundCallback;
				eventCb = AlertSystem::g_eventAddedCallback;
				evidenceDir = AlertSystem::resolveEvidenceDirLocked();
			}
		}
		else if (peopleInZoneCount > 0) {
			AlertSystem::g_consecutiveBadFrames = 0;
			if (AlertSystem::g_alertOnZoneEntry) {
				++AlertSystem::g_consecutiveZoneFrames;
				if (AlertSystem::g_consecutiveZoneFrames >= requiredFrames && isCooldownReady()) {
					shouldTriggerAlert = true;
					triggeredKind = AlertSystem::AlertKind::EnteredDangerZone;
					AlertSystem::g_consecutiveZoneFrames = 0;
					AlertSystem::g_lastAlertTime = nowSteady;
					AlertSystem::g_hasLastAlertTime = true;
					soundEnabled = AlertSystem::g_soundEnabled;
					soundCb = AlertSystem::g_soundCallback;
					eventCb = AlertSystem::g_eventAddedCallback;
					evidenceDir = AlertSystem::resolveEvidenceDirLocked();
				}
			}
			else {
				AlertSystem::g_consecutiveZoneFrames = 0;
			}
		}
		else {
			AlertSystem::g_consecutiveBadFrames = 0;
			AlertSystem::g_consecutiveZoneFrames = 0;
		}

		if (shouldTriggerAlert) {
			AlertSystem::appendSampleLocked(hmsStr, peopleInZoneCount, true);
			AlertSystem::g_lastSampleTime = nowSteady;
			AlertSystem::g_hasLastSampleTime = true;
			AlertSystem::g_lastSamplePeople = peopleInZoneCount;
		}
		else if (shouldSample) {
			AlertSystem::appendSampleLocked(hmsStr, peopleInZoneCount, false);
			AlertSystem::g_lastSampleTime = nowSteady;
			AlertSystem::g_hasLastSampleTime = true;
			AlertSystem::g_lastSamplePeople = peopleInZoneCount;
		}
	}

	if (!shouldTriggerAlert) {
		return;
	}

	const double loggedScore = (triggeredKind == AlertSystem::AlertKind::WrongUniformInZone)
		? worstViolationScore
		: (hasInZoneScore ? minInZoneScore : 0.0);

	// 1. Save evidence image (timestamped)
	std::string savedPath;
	if (!frame.empty()) {
		const std::string filename = "alert_" + fileStamp + ".jpg";
		const std::string candidatePath = AlertSystem::joinPathUtf8(evidenceDir, filename);
		if (AlertSystem::saveEvidenceImage(frame, candidatePath, fullStr, peopleInZoneCount, loggedScore, triggeredKind)) {
			savedPath = candidatePath;
		}
	}

	// 2. Append AlertEvent to shared AppState::get().events (thread-safe)
	AlertEvent ev;
	ev.time = hmsStr;
	ev.peopleInZone = peopleInZoneCount;
	ev.score = loggedScore;
	ev.imagePath = savedPath;
	{
		std::lock_guard<std::mutex> lock(AlertSystem::g_mutex);
		auto& events = AppState::get().events;
		if (AlertSystem::g_eventKinds.size() < events.size()) {
			AlertSystem::g_eventKinds.resize(events.size(), AlertSystem::AlertKind::WrongUniformInZone);
		}
		events.push_back(ev);
		AlertSystem::g_eventKinds.push_back(triggeredKind);
		++AlertSystem::g_eventsVersion;
	}

	// 3. Play alert sound (SystemSounds / SoundPlayer via callback, or Win32 MessageBeep fallback)
	if (soundEnabled) {
		if (soundCb != nullptr) {
			soundCb();
		}
		else {
			MessageBeep(MB_ICONEXCLAMATION);
		}
	}

	// 4. Notify any listener (e.g., open AlertLogForm)
	if (eventCb != nullptr) {
		eventCb();
	}
}
