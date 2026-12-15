#pragma once

#ifdef __cplusplus_cli
#pragma managed(push, off)
#endif

#include <opencv2/core.hpp>
#include <string>
#include <vector>

struct PersonResult {
	cv::Rect  box;               // Person bounding box (image coordinates)
	cv::Point foot;              // Bottom-center foot point for zone test
	bool      inZone = false;
	bool      uniformOk = false;
	double    score = 0.0;       // Uniform similarity score in [0..1]
};

struct AlertEvent {
	std::string time;
	int         peopleInZone = 0;
	double      score = 0.0;
	std::string imagePath;
};

class AppState {
public:
	std::vector<cv::Point>  zone;            // Written by Member 1
	cv::Mat                 refHist;         // Written by Member 2
	double                  threshold = 0.6; // Written by Member 2
	int                     alertFrames = 5;
	std::vector<AlertEvent> events;          // Appended by Member 1, read by Member 3

	static AppState& get();

private:
	AppState() = default;
	AppState(const AppState&) = delete;
	AppState& operator=(const AppState&) = delete;
};

// Shared team interface functions (from Uniform_Access_Guard_Plan.pdf Section 2.1)
std::vector<cv::Rect> detectPeople(const cv::Mat& frame);                      // Member 1
bool                  inZone(const cv::Point& foot);                           // Member 1
cv::Mat               calcTorsoHist(const cv::Mat& frame, const cv::Rect& person); // Member 2
double                uniformScore(const cv::Mat& hist);                       // Member 2
void                  raiseAlert(const cv::Mat& frame, const std::vector<PersonResult>& results); // Member 3

#ifdef __cplusplus_cli
#pragma managed(pop)
System::Drawing::Bitmap^ MatToBitmap(const cv::Mat& m);                        // Shared utility
#endif
