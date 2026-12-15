#pragma once

// Form 1 (Member 1): native people detection (YOLOv8n via cv::dnn), zone test and overlay drawing.
// Shared interface functions detectPeople() / inZone() are declared in AppState.h.

#ifdef __cplusplus_cli
#pragma managed(push, off)
#endif

#include <opencv2/core.hpp>
#include <string>
#include <vector>

struct PersonResult;

namespace MonitorVision {

	constexpr int   kInputSize = 640;      // YOLOv8n export size
	constexpr float kConfThreshold = 0.40f;
	constexpr float kNmsThreshold = 0.45f;
	constexpr int   kPersonClassId = 0;    // COCO "person"

	// Loads yolov8n.onnx from raw bytes (caller reads the file, so Thai/Unicode paths are safe).
	bool loadModel(const std::vector<unsigned char>& onnxBytes, std::string& errorOut);
	bool isModelLoaded();
	double lastInferenceMs();

	// Fills zone / torso score / uniformOk for already-detected boxes.
	// Without a reference shirt, people in the zone are marked OK so raiseAlert() never fires falsely.
	std::vector<PersonResult> evaluatePeople(const cv::Mat& frame, const std::vector<cv::Rect>& boxes, bool hasReference);

	struct OverlayOptions {
		bool hasReference = false;
		bool drawingZone = false;
		std::vector<cv::Point> draftZone;   // points clicked so far while drawing
		bool hasCursor = false;
		cv::Point cursor;                   // mouse position (image coordinates) for the rubber-band line
	};

	// Draws restricted zone, person boxes (gray / green / red / amber), torso dashed box and labels in place.
	void drawOverlay(cv::Mat& canvas, const std::vector<PersonResult>& results, const OverlayOptions& opt);

} // namespace MonitorVision

#ifdef __cplusplus_cli
#pragma managed(pop)
#endif
