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
	bool isSegModel();   // yolov8n-seg.onnx loaded: person boxes come with body masks

	// One body outline set per person (several pieces if e.g. an arm is separated from the torso).
	using Silhouette = std::vector<std::vector<cv::Point>>;
	// Optional second model, yolov8n-pose.onnx (320 px input): shoulders + hips give the shirt box directly.
	bool loadPoseModel(const std::vector<unsigned char>& onnxBytes, std::string& errorOut);
	bool isPoseLoaded();
	double lastPoseMs();
	// Shirt box from pose keypoints (17 COCO points, x/y/confidence): between the shoulders, from just below
	// the shoulder line to just above the hips (or one shoulder-width down when the hips are out of view).
	// Empty when the shoulders are not confidently visible.
	cv::Rect torsoFromKeypoints(const std::vector<cv::Point3f>& kpts, const cv::Size& frameSize);

	// Person boxes; with a seg model also fills `silhouettes` (parallel to the boxes, frame coordinates); with the
	// pose model loaded also fills `torsoHints` (shirt box per person, empty rect = not found).
	std::vector<cv::Rect> detectPeopleWithMasks(const cv::Mat& frame, std::vector<Silhouette>* silhouettes,
		std::vector<cv::Rect>* torsoHints = nullptr);
	double lastInferenceMs();

	// Camera view flip (mirror left-right / upside-down), shared by Form 1 and Form 2, thread-safe.
	// Applied to every captured frame before detection, so boxes, zone and display stay consistent.
	void setFlip(bool horizontal, bool vertical);
	bool flipHorizontal();
	bool flipVertical();
	void applyFlip(cv::Mat& frame);

	// Opens webcam #0 requesting MJPG 1280x720 @ 30 FPS (falls back to 640x480 @ 30 FPS if < 25 FPS).
	// Prefers CAP_MSMF (faster open and reliable 30 FPS on Windows 10/11) with fallback to CAP_DSHOW.
	bool openCameraOptimal(cv::VideoCapture& cap, cv::Mat& firstFrame, std::string& backendOut);

	// Fills zone / torso score / uniformOk for already-detected boxes (everyone is scored, in or out of the zone).
	// Without a reference shirt, people in the zone are marked OK so raiseAlert() never fires falsely.
	// Box to hand to calcTorsoHist()/computeTorsoRect(). When the feet are cut off by the bottom edge
	// (seated / close to the camera) the box is upper-body only, so it is shifted to put the torso crop on the shirt.
	cv::Rect torsoProbeBox(const cv::Size& frameSize, const cv::Rect& personBox);

	// `silhouettes` (optional, parallel to `boxes`): body outlines from the seg model.
	// Zone rule: a person is "in zone" as soon as ANY part of the body (outline, or the box when there is no
	// outline) touches the zone. The shirt colour is measured on body pixels only (no wall / background).
	// `torsoHints` (optional, parallel to `boxes`): shirt boxes from the pose model; used first when not empty.
	std::vector<PersonResult> evaluatePeople(const cv::Mat& frame, const std::vector<cv::Rect>& boxes, bool hasReference,
		const std::vector<Silhouette>* silhouettes = nullptr, const std::vector<cv::Rect>* torsoHints = nullptr);

	// Shirt area from a body mask (box coordinates, CV_8U): the point deepest inside the body (distance transform)
	// is the middle of the trunk - arms, legs and the head are thinner - so the crop lands on the chest whether the
	// person stands, sits close to the camera or raises an arm. Box sides on the frame edge are treated as
	// "body continues", not as the body's outline. Returns frame coordinates, empty if the body is too small.
	cv::Rect torsoFromMask(const cv::Mat& bodyMask, const cv::Rect& box, const cv::Size& frameSize);

	// True when the body (or the box if `body` is empty) overlaps `zone` by at least one pixel; `fracOut` = overlap share.
	bool touchesZone(const cv::Rect& box, const Silhouette& body, const std::vector<cv::Point>& zone, double& fracOut);

	// Simple IoU tracker: gives each person a stable ID across detections, smooths the uniform verdict
	// over the last few detections (majority vote, removes one-frame flicker), steadies the shirt box and score
	// shown on screen (moving average per person) and counts unique people
	// that entered the zone (each ID counted once). UI thread only.
	class PersonTracker {
	public:
		static constexpr double kMinIou = 0.3;     // same person if boxes overlap this much
		static constexpr int    kMaxMissed = 15;   // detections a track survives without a match
		static constexpr int    kVoteWindow = 5;   // uniform verdict = majority of the last N votes

		void update(std::vector<PersonResult>& results);
		void reset();
		int uniqueZoneEntries() const { return m_uniqueZoneEntries; }
		int activeTracks() const { return static_cast<int>(m_tracks.size()); }

	private:
		static constexpr double kSmooth = 0.4;     // display smoothing of the shirt box / score (0 = frozen, 1 = raw)

		struct Track {
			int id = 0;
			cv::Rect box;
			cv::Rect2d torso;                      // smoothed shirt box shown on screen
			double score = -1.0;                   // smoothed score shown on screen
			int missed = 0;
			std::vector<bool> votes;               // newest last, at most kVoteWindow
			bool countedInZone = false;
		};
		std::vector<Track> m_tracks;
		int m_nextId = 1;
		int m_uniqueZoneEntries = 0;
	};

	// Copy of `canvas` with each person's head area pixelated, for alert evidence images (PDPA):
	// the operator still sees the live view unchanged, stored evidence does not show faces.
	cv::Mat anonymizeForEvidence(const cv::Mat& canvas, const std::vector<PersonResult>& results);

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
		std::vector<Silhouette> silhouettes; // Body outlines per box (seg model), may be empty
		std::vector<cv::Rect> torsoHints;  // Shirt box per box (pose model), may be empty
		unsigned long long frameSeq = 0;   // Monotonic captured frame sequence
		unsigned long long detSeq = 0;     // Monotonic completed YOLO inference sequence
		double detFps = 0.0;               // Measured YOLO detections/sec
		bool captureEnded = false;         // True on video EOF or camera read failure
		bool isVideo = false;
		bool reconnecting = false;         // True while the camera is auto-reconnecting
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
		// If `reconnectConfig` is set (IP or USB camera), stream drops / unplugging trigger automatic reconnect.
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
