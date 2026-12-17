#pragma once

// Native camera management: Windows USB/Virtual Camera enumeration (Media Foundation + DirectShow),
// IP Camera (RTSP / HTTP MJPEG) opening with timeout & RTSP transport options,
// DPAPI credential encryption, YAML config persistence (camera_config.yml),
// and a non-blocking LiveFrameGrabber for Form 2 preview.

#ifdef __cplusplus_cli
#pragma managed(push, off)
#endif

#include <opencv2/core.hpp>
#ifndef __cplusplus_cli
#include <atomic>
#endif
#include <string>
#include <vector>

namespace cv {
	class VideoCapture;
}

namespace CameraManager {

	enum class CameraKind {
		Usb = 0,
		Ip  = 1
	};

	enum class UsbResolution {
		AutoOptimal = 0, // 1280x720@30 MJPG, fallback to 640x480@30 if < 25 FPS
		Fhd1080p    = 1, // 1920x1080
		Hd720p      = 2, // 1280x720
		Sd480p      = 3  // 640x480
	};

	enum class RtspTransport {
		Tcp  = 0, // Recommended for CCTV/RTSP stability
		Udp  = 1,
		Auto = 2
	};

	struct UsbCameraDevice {
		std::string displayName;   // Friendly name from Windows (UTF-8)
		std::string devicePath;    // Canonical hardware/symbolic link ID
		int msmfIndex = -1;        // Exact OpenCV CAP_MSMF index, or -1 if unavailable
		int dshowIndex = -1;       // Exact OpenCV CAP_DSHOW index, or -1 if unavailable
		int fallbackIndex = 0;     // Display index / CAP_ANY fallback
	};

	struct IpCameraPreset {
		std::string name;          // Friendly profile name (UTF-8)
		std::string url;           // Stream URL (rtsp:// or http://)
		std::string username;      // Optional separate username
		std::string password;      // Plaintext in memory only (DPAPI-encrypted on disk)
		bool rememberPassword = true;
		RtspTransport transport = RtspTransport::Tcp;
	};

	struct CameraConfig {
		CameraKind kind = CameraKind::Usb;

		// USB / Virtual Camera fields
		int usbIndex = 0;
		int msmfIndex = -1;
		int dshowIndex = -1;
		std::string usbDeviceName;
		std::string usbDevicePath;
		UsbResolution usbResolution = UsbResolution::AutoOptimal;

		// IP Camera fields
		std::string ipName;
		std::string ipUrl;
		std::string ipUsername;
		std::string ipPassword;    // Plaintext in memory only
		bool ipRememberPassword = true;
		RtspTransport rtspTransport = RtspTransport::Tcp;
		int timeoutMs = 8000;
	};

	struct CameraOpenResult {
		bool ok = false;
		cv::Mat firstFrame;
		std::string backend;       // e.g. "MSMF", "DSHOW", "FFMPEG/TCP", "FFMPEG/HTTP"
		double measuredFps = 0.0;
		std::string errorMessage;  // UTF-8 error detail for UI
	};

	struct CameraSettings {
		CameraConfig lastCamera;
		std::vector<IpCameraPreset> presets;
	};

	// Enumerates all USB and Virtual cameras on Windows via Media Foundation + DirectShow.
	std::vector<UsbCameraDevice> enumerateUsbCameras();

	// Webcam type for the picker: laptop built-in (Windows local-machine container or name), plug-in USB, or virtual (OBS etc.).
	enum class UsbCameraType { BuiltIn = 0, Usb = 1, Virtual = 2 };
	UsbCameraType classifyCamera(const UsbCameraDevice& dev);
	std::string cameraTypeLabel(UsbCameraType type);

	// URL validation, credential injection (RFC 3986 percent-encoding), password masking & stripping.
	bool validateIpUrl(const std::string& url, std::string& errorOut);
	std::string buildEffectiveUrl(const std::string& rawUrl, const std::string& username, const std::string& password);
	std::string maskUrlCredentials(const std::string& url);
	std::string stripUrlPassword(const std::string& url);
	std::string describeCamera(const CameraConfig& cfg);
	std::string resolutionLabel(UsbResolution res);
	std::string transportLabel(RtspTransport transport);

	// Windows DPAPI encryption (CurrentUser scope) + Base64 encoding ("dpapi:...").
	std::string protectSecret(const std::string& plaintext);
	std::string unprotectSecret(const std::string& encoded);

	// Opens either a USB/Virtual camera or an IP Camera stream into `cap`.
	bool openCamera(cv::VideoCapture& cap, const CameraConfig& cfg, CameraOpenResult& outResult);
#ifndef __cplusplus_cli
	bool openCamera(cv::VideoCapture& cap, const CameraConfig& cfg, CameraOpenResult& outResult,
		const std::atomic<bool>* cancelFlag);
#endif

	// Non-blocking background camera opener with cooperative cancellation (PIMPL keeps <thread>/<atomic> native).
	class AsyncCameraOpener {
	public:
		AsyncCameraOpener();
		~AsyncCameraOpener();
		AsyncCameraOpener(const AsyncCameraOpener&) = delete;
		AsyncCameraOpener& operator=(const AsyncCameraOpener&) = delete;

		// Starts opening `cfg` on a background thread. If `keepCaptureOpen == false`, tests & releases immediately.
		void start(const CameraConfig& cfg, bool keepCaptureOpen);
		// Signals cancel and detaches immediately so UI unlocks with zero wait.
		void cancel();
		bool isBusy() const;
		// Returns true once the background task has completed (populates outputs and clears busy state).
		bool pollResult(cv::VideoCapture& outCap, CameraOpenResult& outResult, CameraConfig& outConfig, bool& outWasConnect);

	private:
		struct Impl;
		Impl* m_impl;
	};

	// Config file path (<ExeDir>\camera_config.yml) & YAML persistence (Unicode-path safe).
	std::string defaultConfigFilePath();
	bool loadSettingsFromFile(const std::string& filePath, CameraSettings& outSettings);
	bool saveSettingsToFile(const std::string& filePath, const CameraSettings& settings);

	// Process-wide shared camera settings (auto-loads camera_config.yml once, shared across Form 1 & Form 2).
	CameraSettings getSharedSettings();
	void updateLastCamera(const CameraConfig& cfg, bool persistToDisk = true);
	void upsertIpPreset(const IpCameraPreset& preset, bool persistToDisk = true);
	void removeIpPreset(const std::string& nameOrUrl, bool persistToDisk = true);

	// Lightweight non-blocking background frame reader for Form 2 live preview (prevents UI freeze on IP streams).
	class LiveFrameGrabber {
	public:
		LiveFrameGrabber();
		~LiveFrameGrabber();
		LiveFrameGrabber(const LiveFrameGrabber&) = delete;
		LiveFrameGrabber& operator=(const LiveFrameGrabber&) = delete;

		void start(cv::VideoCapture* cap, const cv::Mat& seedFrame);
		void stop();
		bool isRunning() const;
		bool fetchLatest(cv::Mat& outFrame, unsigned long long& outSeq, bool& outStreamLost);

	private:
		struct Impl;
		Impl* m_impl;
	};

} // namespace CameraManager

#ifdef __cplusplus_cli
#pragma managed(pop)
#endif
