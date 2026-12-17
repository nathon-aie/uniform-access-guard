#pragma once

#ifdef __cplusplus_cli
#pragma managed(push, off)
#endif

#include <opencv2/core.hpp>
#include <cstdint>
#include <string>
#include <vector>

struct AlertEvent;
struct PersonResult;

namespace AlertSystem {

	// =========================================================================
	// 1. Data Types & Callbacks
	// =========================================================================
	enum class AlertKind {
		WrongUniformInZone = 0,
		EnteredDangerZone = 1
	};

	struct LiveZoneStatus {
		int peopleInZone = 0;
		bool hasViolation = false;
	};

	struct PeopleSample {
		std::string time;
		int peopleInZone = 0;
		bool isAlert = false;
	};

	using AlertSoundCallback = void(*)();
	using AlertEventCallback = void(*)();

	// =========================================================================
	// 2. Configuration & Runtime State
	// =========================================================================
	void resetState();
	int  getConsecutiveBadFrames();

	void setSoundEnabled(bool enabled);
	bool isSoundEnabled();

	void setAlertOnZoneEntry(bool enabled);
	bool isAlertOnZoneEntryEnabled();

	void setCooldownSeconds(double seconds);
	double getCooldownSeconds();

	void setEvidenceDirectory(const std::string& dirUtf8);
	std::string getEvidenceDirectory();

	void setSoundCallback(AlertSoundCallback cb);
	void setEventAddedCallback(AlertEventCallback cb);

	// =========================================================================
	// 3. Timeline, Thread-Safe Events Access & Statistics
	// =========================================================================
	void recordPeopleSample(const std::string& timeStr, int peopleInZone, bool isAlert = false);
	std::vector<PeopleSample> getPeopleHistory();
	std::uint64_t getHistoryVersion();
	std::uint64_t getEventsVersion();
	std::vector<AlertEvent> getEventsSnapshot();
	std::vector<AlertKind> getEventKindsSnapshot();
	AlertKind getEventKindAt(std::size_t index);
	LiveZoneStatus getLiveZoneStatus();
	std::size_t getEventCount();
	void clearAllLogs();
	int getMaxPeopleInZone(const std::vector<AlertEvent>& events);
	int getTotalAlertCount(const std::vector<AlertEvent>& events);

	// =========================================================================
	// 4. Evidence Image I/O & Excel-Compatible CSV Export
	// =========================================================================
	bool saveEvidenceImage(const cv::Mat& frame,
		const std::string& filePathUtf8,
		const std::string& timestampText,
		int peopleInZone,
		double score,
		AlertKind kind = AlertKind::WrongUniformInZone);

	bool exportEventsToCsv(const std::string& filePathUtf8,
		const std::vector<AlertEvent>& events);

	// =========================================================================
	// 5. Statistics Chart & Standalone Demo Helper
	// =========================================================================
	cv::Mat renderStatsChart(const std::vector<PeopleSample>& history,
		const std::vector<AlertEvent>& events,
		int width,
		int height);

	bool triggerSimulatedAlert();

} // namespace AlertSystem

#ifdef __cplusplus_cli
#pragma managed(pop)
#endif
