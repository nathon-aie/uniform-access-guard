#pragma once

// Form 1 (Member 1): native people detection (YOLOv8n via cv::dnn), zone test and overlay drawing.
// Shared interface functions detectPeople() / inZone() are declared in AppState.h.

#ifdef __cplusplus_cli
#pragma managed(push, off)
#endif

#include <opencv2/core.hpp>
#include "CameraManager.h"
#include <string>
#include <vector>

namespace cv {
	class VideoCapture;
}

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

	// Opens webcam #0 requesting MJPG 1280x720 @ 30 FPS (falls back to 640x480 @ 30 FPS if < 25 FPS).
	// Prefers CAP_MSMF (faster open and reliable 30 FPS on Windows 10/11) with fallback to CAP_DSHOW.
	bool openCameraOptimal(cv::VideoCapture& cap, cv::Mat& firstFrame, std::string& backendOut);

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

	struct PipelineFrame {
		cv::Mat frame;                     // Latest captured frame for smooth display
		cv::Mat detFrame;                  // Exact frame matching `boxes` (for accurate torso crop)
		std::vector<cv::Rect> boxes;       // Latest YOLO detections
		unsigned long long frameSeq = 0;   // Monotonic captured frame sequence
		unsigned long long detSeq = 0;     // Monotonic completed YOLO inference sequence
		double detFps = 0.0;               // Measured YOLO detections/sec
		bool captureEnded = false;         // True on video EOF or camera read failure
		bool isVideo = false;
		bool reconnecting = false;         // True while IP camera is auto-reconnecting
		int reconnectAttempt = 0;          // 1-based reconnect attempt count
		std::string statusDetail;          // Optional backend or reconnect error detail
	};

	// Native background capture + YOLO worker pipeline (PIMPL keeps <thread>/<mutex> out of /clr headers).
	class AsyncPipeline {
	public:
		AsyncPipeline();
		~AsyncPipeline();
		AsyncPipeline(const AsyncPipeline&) = delete;
		AsyncPipeline& operator=(const AsyncPipeline&) = delete;

		// Starts capture and YOLO worker threads. Caller keeps `cap` alive until stop() returns.
		// `wakeupHwnd` receives PostMessageW(hwnd, wakeupMsg, 0, 0) coalesced on each new frame/detection.
		// If `reconnectConfig` points to an IP camera config, stream drops trigger automatic reconnect.
		void start(cv::VideoCapture* cap, const cv::Mat& seedFrame, bool isVideo, double videoFps,
			void* wakeupHwnd, unsigned int wakeupMsg,
			const CameraManager::CameraConfig* reconnectConfig = nullptr);
		void stop();
		bool isRunning() const;

		// Atomically clears the wake-pending flag and retrieves the latest pipeline snapshot.
		bool fetchLatest(PipelineFrame& out);
		void acknowledgeWake();

	private:
		struct Impl;
		Impl* m_impl;
	};

} // namespace MonitorVision

#ifdef __cplusplus_cli
#pragma managed(pop)
#endif
