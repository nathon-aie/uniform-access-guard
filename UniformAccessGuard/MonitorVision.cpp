#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")

#include "MonitorVision.h"
#include "AppState.h"
#include "UniformAnalysis.h"

#include <opencv2/dnn.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/videoio.hpp>
#if CV_VERSION_MAJOR >= 5
#include <opencv2/geometry/2d.hpp>
#endif
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

namespace {
	std::mutex g_netMutex;
	cv::dnn::Net g_net;
	cv::Mat g_letterbox;
	int g_prevNw = -1;
	int g_prevNh = -1;
	std::atomic<bool> g_loaded{ false };
	std::atomic<double> g_lastMs{ 0.0 };

	// Palette (BGR) — matches the Form 1 UI tokens (Tailwind slate / green / red / amber / blue).
	const cv::Scalar kGray(184, 163, 148);   // #94A3B8 outside zone
	const cv::Scalar kGreen(94, 197, 34);    // #22C55E authorized
	const cv::Scalar kRed(68, 68, 239);      // #EF4444 wrong uniform
	const cv::Scalar kAmber(11, 158, 245);   // #F59E0B no reference / drafting
	const cv::Scalar kZone(68, 68, 239);
	const cv::Scalar kWhite(255, 255, 255);

	int strokeFor(const cv::Mat& m) {
		return std::max(2, static_cast<int>(std::min(m.cols, m.rows) / 360));
	}

	void drawDashedRect(cv::Mat& img, const cv::Rect& r, const cv::Scalar& color, int thickness) {
		const int dash = 8 + thickness * 2;
		auto dashedLine = [&](cv::Point a, cv::Point b) {
			const double len = std::hypot(b.x - a.x, b.y - a.y);
			for (double t = 0; t < len; t += dash * 2) {
				const double t2 = std::min(t + dash, len);
				cv::Point p1(a.x + static_cast<int>((b.x - a.x) * t / len), a.y + static_cast<int>((b.y - a.y) * t / len));
				cv::Point p2(a.x + static_cast<int>((b.x - a.x) * t2 / len), a.y + static_cast<int>((b.y - a.y) * t2 / len));
				cv::line(img, p1, p2, color, thickness, cv::LINE_AA);
			}
		};
		const cv::Point tl = r.tl(), tr(r.x + r.width, r.y), br = r.br(), bl(r.x, r.y + r.height);
		dashedLine(tl, tr); dashedLine(tr, br); dashedLine(br, bl); dashedLine(bl, tl);
	}

	// Filled label chip anchored above `anchor` (or inside the frame when there is no room).
	void drawChip(cv::Mat& img, const std::string& text, cv::Point anchor, const cv::Scalar& bg, double scale) {
		int base = 0;
		const int thick = std::max(1, static_cast<int>(scale * 2));
		const cv::Size ts = cv::getTextSize(text, cv::FONT_HERSHEY_SIMPLEX, scale, thick, &base);
		const int padX = static_cast<int>(8 * scale * 2), padY = static_cast<int>(5 * scale * 2);
		cv::Rect chip(anchor.x, anchor.y - ts.height - padY * 2, ts.width + padX * 2, ts.height + padY * 2);
		if (chip.y < 0) chip.y = anchor.y;
		chip.x = std::clamp(chip.x, 0, std::max(0, img.cols - chip.width));
		cv::rectangle(img, chip, bg, cv::FILLED, cv::LINE_AA);
		cv::putText(img, text, cv::Point(chip.x + padX, chip.y + padY + ts.height), cv::FONT_HERSHEY_SIMPLEX, scale, kWhite, thick, cv::LINE_AA);
	}
}

namespace MonitorVision {

	bool loadModel(const std::vector<unsigned char>& onnxBytes, std::string& errorOut) {
		std::lock_guard<std::mutex> lock(g_netMutex);
		g_loaded.store(false, std::memory_order_release);
		if (onnxBytes.empty()) {
			errorOut = "model file is empty";
			return false;
		}
		try {
			g_net = cv::dnn::readNetFromONNX(onnxBytes);
			g_net.setPreferableBackend(cv::dnn::DNN_BACKEND_OPENCV);
			g_net.setPreferableTarget(cv::dnn::DNN_TARGET_CPU);
			const bool ok = !g_net.empty();
			g_loaded.store(ok, std::memory_order_release);
			if (!ok) errorOut = "readNetFromONNX returned an empty network";
			return ok;
		}
		catch (const cv::Exception& e) {
			errorOut = e.what();
			return false;
		}
	}

	bool isModelLoaded() { return g_loaded.load(std::memory_order_acquire); }
	double lastInferenceMs() { return g_lastMs.load(std::memory_order_relaxed); }

	bool openCameraOptimal(cv::VideoCapture& cap, cv::Mat& firstFrame, std::string& backendOut) {
		firstFrame.release();
		backendOut.clear();
		if (cap.isOpened()) cap.release();

		const int mjpg = cv::VideoWriter::fourcc('M', 'J', 'P', 'G');
		struct BackendTry {
			int api;
			const char* name;
		};
		const BackendTry backends[] = {
			{ cv::CAP_MSMF,  "MSMF"  },
			{ cv::CAP_DSHOW, "DSHOW" },
			{ cv::CAP_ANY,   "AUTO"  }
		};

		auto configureAndWarmup = [&](int w, int h, cv::Mat& outFrame, double& measuredFps) -> bool {
			cap.set(cv::CAP_PROP_FOURCC, static_cast<double>(mjpg));
			cap.set(cv::CAP_PROP_FRAME_WIDTH, static_cast<double>(w));
			cap.set(cv::CAP_PROP_FRAME_HEIGHT, static_cast<double>(h));
			cap.set(cv::CAP_PROP_FPS, 30.0);
			cap.set(cv::CAP_PROP_BUFFERSIZE, 1.0);

			cv::Mat tmp;
			bool gotFirst = false;
			for (int i = 0; i < 12; ++i) {
				if (cap.read(tmp) && !tmp.empty()) {
					gotFirst = true;
					// Discard initial 2 warmup frames whose exposure/timing can spike.
					if (i >= 2) break;
				}
			}
			if (!gotFirst || tmp.empty()) return false;

			// Measure real capture cadence over 6 frames (~200 ms at 30 FPS).
			const int probeFrames = 6;
			int readOk = 0;
			const auto t0 = std::chrono::steady_clock::now();
			for (int i = 0; i < probeFrames; ++i) {
				if (!cap.read(tmp) || tmp.empty()) break;
				++readOk;
			}
			const double elapsedSec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
			measuredFps = (readOk >= 2 && elapsedSec > 1e-4) ? (readOk / elapsedSec) : 0.0;
			outFrame = tmp;
			return !outFrame.empty();
		};

		for (const BackendTry& b : backends) {
			if (!cap.open(0, b.api)) continue;

			cv::Mat frameHd;
			double fpsHd = 0.0;
			if (configureAndWarmup(1280, 720, frameHd, fpsHd)) {
				if (fpsHd >= 25.0) {
					firstFrame = frameHd;
					backendOut = b.name;
					return true;
				}
				// 1280x720 could not sustain >= 25 FPS: fall back to 640x480 @ 30 FPS.
				cv::Mat frameSd;
				double fpsSd = 0.0;
				if (configureAndWarmup(640, 480, frameSd, fpsSd)) {
					firstFrame = frameSd;
					backendOut = b.name;
					return true;
				}
				firstFrame = frameHd;
				backendOut = b.name;
				return true;
			}

			// Fallback directly to 640x480 if 1280x720 failed to produce a frame.
			cv::Mat frameSd;
			double fpsSd = 0.0;
			if (configureAndWarmup(640, 480, frameSd, fpsSd)) {
				firstFrame = frameSd;
				backendOut = b.name;
				return true;
			}
			cap.release();
		}
		return false;
	}

	std::vector<PersonResult> evaluatePeople(const cv::Mat& frame, const std::vector<cv::Rect>& boxes, bool hasReference) {
		std::vector<PersonResult> results;
		results.reserve(boxes.size());
		const double threshold = AppState::get().threshold;
		for (const cv::Rect& box : boxes) {
			PersonResult pr;
			pr.box = box;
			pr.foot = cv::Point(box.x + box.width / 2, box.y + box.height);
			pr.inZone = inZone(pr.foot);
			if (pr.inZone && hasReference) {
				pr.score = uniformScore(calcTorsoHist(frame, box));
				pr.uniformOk = pr.score >= threshold;
			}
			else {
				pr.uniformOk = true; // outside the zone (or no reference yet): never counts as a violation
			}
			results.push_back(pr);
		}
		return results;
	}

	void drawOverlay(cv::Mat& canvas, const std::vector<PersonResult>& results, const OverlayOptions& opt) {
		if (canvas.empty()) return;
		const int stroke = strokeFor(canvas);
		const double textScale = std::max(0.45, std::min(canvas.cols, canvas.rows) / 1100.0);

		// 1) Restricted zone: translucent fill (blended only within bounding ROI) + outline + title chip
		const std::vector<cv::Point>& zone = AppState::get().zone;
		if (zone.size() >= 3) {
			const cv::Rect zRect = cv::boundingRect(zone) & cv::Rect(0, 0, canvas.cols, canvas.rows);
			if (zRect.width > 0 && zRect.height > 0) {
				std::vector<cv::Point> localZone;
				localZone.reserve(zone.size());
				for (const cv::Point& pt : zone) {
					localZone.emplace_back(pt.x - zRect.x, pt.y - zRect.y);
				}
				cv::Mat roi = canvas(zRect);
				cv::Mat tint = roi.clone();
				cv::fillPoly(tint, std::vector<std::vector<cv::Point>>{ localZone }, kZone, cv::LINE_AA);
				cv::addWeighted(tint, 0.18, roi, 0.82, 0.0, roi);
			}
			cv::polylines(canvas, zone, true, kZone, stroke, cv::LINE_AA);
			drawChip(canvas, "RESTRICTED ZONE", zone.front(), kZone, textScale);
		}

		// 2) Zone draft while the user is clicking points
		if (opt.drawingZone && !opt.draftZone.empty()) {
			cv::polylines(canvas, opt.draftZone, false, kAmber, stroke, cv::LINE_AA);
			if (opt.hasCursor) {
				cv::line(canvas, opt.draftZone.back(), opt.cursor, kAmber, std::max(1, stroke - 1), cv::LINE_AA);
			}
			for (const cv::Point& p : opt.draftZone) {
				cv::circle(canvas, p, stroke * 3, kWhite, cv::FILLED, cv::LINE_AA);
				cv::circle(canvas, p, stroke * 3, kAmber, stroke, cv::LINE_AA);
			}
		}

		// 3) People
		char label[64];
		for (const PersonResult& pr : results) {
			cv::Scalar color = kGray;
			if (!pr.inZone) {
				std::snprintf(label, sizeof(label), "Outside");
			}
			else if (!opt.hasReference) {
				color = kAmber;
				std::snprintf(label, sizeof(label), "No reference");
			}
			else if (pr.uniformOk) {
				color = kGreen;
				std::snprintf(label, sizeof(label), "Authorized %.2f", pr.score);
			}
			else {
				color = kRed;
				std::snprintf(label, sizeof(label), "ALERT %.2f", pr.score);
			}

			cv::rectangle(canvas, pr.box, color, stroke, cv::LINE_AA);
			if (pr.inZone) {
				drawDashedRect(canvas, UniformAnalysis::computeTorsoRect(canvas.size(), pr.box), color, std::max(1, stroke - 1));
			}
			cv::circle(canvas, pr.foot, stroke * 2 + 1, color, cv::FILLED, cv::LINE_AA);
			cv::circle(canvas, pr.foot, stroke * 2 + 1, kWhite, 1, cv::LINE_AA);
			drawChip(canvas, label, pr.box.tl(), color, textScale);
		}
	}

	// -----------------------------------------------------------------------
	// AsyncPipeline (Capture Thread + YOLO Worker Thread + Coalesced Wakeup)
	// -----------------------------------------------------------------------

	struct AsyncPipeline::Impl {
		std::thread captureThread;
		std::thread yoloThread;
		std::atomic<bool> running{ false };
		std::atomic<bool> stopRequested{ false };
		std::atomic<bool> wakePending{ false };

		HWND wakeupHwnd = nullptr;
		UINT wakeupMsg = 0;

		std::mutex stateMutex;
		std::condition_variable yoloCv;
		std::condition_variable stopCv;

		cv::Mat latestFrame;
		unsigned long long frameSeq = 0;
		cv::Mat latestDetFrame;
		std::vector<cv::Rect> latestBoxes;
		unsigned long long detSeq = 0;
		double detFps = 0.0;
		bool captureEnded = false;
		bool isVideo = false;
		bool reconnecting = false;
		int reconnectAttempt = 0;
		std::string statusDetail;
		bool enableAutoReconnect = false;
		CameraManager::CameraConfig reconnectCfg;

		void postWake() {
			if (wakeupHwnd != nullptr && wakeupMsg != 0 &&
				!wakePending.exchange(true, std::memory_order_acq_rel)) {
				::PostMessageW(wakeupHwnd, wakeupMsg, 0, 0);
			}
		}

		struct TimerResGuard {
			bool active = false;
			TimerResGuard() { active = (::timeBeginPeriod(1) == TIMERR_NOERROR); }
			~TimerResGuard() { if (active) ::timeEndPeriod(1); }
		};
	};

	AsyncPipeline::AsyncPipeline() : m_impl(new Impl()) {}

	AsyncPipeline::~AsyncPipeline() {
		stop();
		delete m_impl;
		m_impl = nullptr;
	}

	void AsyncPipeline::start(cv::VideoCapture* cap, const cv::Mat& seedFrame, bool isVideo, double videoFps,
		void* wakeupHwnd, unsigned int wakeupMsg,
		const CameraManager::CameraConfig* reconnectConfig) {
		stop();
		if (cap == nullptr || !cap->isOpened()) return;

		Impl* d = m_impl;
		{
			std::lock_guard<std::mutex> lock(d->stateMutex);
			d->latestFrame = seedFrame;
			d->frameSeq = seedFrame.empty() ? 0 : 1;
			d->latestDetFrame.release();
			d->latestBoxes.clear();
			d->detSeq = 0;
			d->detFps = 0.0;
			d->captureEnded = false;
			d->isVideo = isVideo;
			d->reconnecting = false;
			d->reconnectAttempt = 0;
			d->statusDetail.clear();
			d->enableAutoReconnect = (!isVideo && reconnectConfig != nullptr && reconnectConfig->kind == CameraManager::CameraKind::Ip);
			if (d->enableAutoReconnect) {
				d->reconnectCfg = *reconnectConfig;
			}
			else {
				d->reconnectCfg = CameraManager::CameraConfig{};
			}
		}
		d->wakeupHwnd = static_cast<HWND>(wakeupHwnd);
		d->wakeupMsg = static_cast<UINT>(wakeupMsg);
		d->stopRequested.store(false, std::memory_order_release);
		d->wakePending.store(false, std::memory_order_release);
		d->running.store(true, std::memory_order_release);

		// Worker 1: YOLO inference always processes the newest available frame (drops stale intermediate frames).
		d->yoloThread = std::thread([d]() {
			unsigned long long lastProcessedSeq = 0;
			std::deque<std::chrono::steady_clock::time_point> detTimes;
			while (true) {
				cv::Mat workFrame;
				unsigned long long mySeq = 0;
				{
					std::unique_lock<std::mutex> lock(d->stateMutex);
					d->yoloCv.wait(lock, [d, lastProcessedSeq]() {
						return d->stopRequested.load(std::memory_order_acquire) ||
							(d->frameSeq != lastProcessedSeq && !d->latestFrame.empty());
					});
					if (d->stopRequested.load(std::memory_order_acquire)) break;
					workFrame = d->latestFrame;
					mySeq = d->frameSeq;
				}
				lastProcessedSeq = mySeq;

				std::vector<cv::Rect> boxes = detectPeople(workFrame);
				if (d->stopRequested.load(std::memory_order_acquire)) break;

				const auto now = std::chrono::steady_clock::now();
				detTimes.push_back(now);
				while (detTimes.size() > 2 &&
					std::chrono::duration<double>(now - detTimes.front()).count() > 1.0) {
					detTimes.pop_front();
				}
				double computedDetFps = 0.0;
				if (detTimes.size() >= 2) {
					const double span = std::chrono::duration<double>(detTimes.back() - detTimes.front()).count();
					if (span > 1e-4) computedDetFps = (detTimes.size() - 1) / span;
				}
				else {
					const double ms = lastInferenceMs();
					if (ms > 0.1) computedDetFps = 1000.0 / ms;
				}

				{
					std::lock_guard<std::mutex> lock(d->stateMutex);
					d->latestDetFrame = workFrame;
					d->latestBoxes = std::move(boxes);
					++d->detSeq;
					d->detFps = computedDetFps;
				}
				d->postWake();
			}
		});

		// Worker 2: Continuous webcam capture (or native-FPS paced video reader).
		const double clampedFps = (videoFps >= 1.0 && videoFps <= 120.0) ? videoFps : 30.0;
		d->captureThread = std::thread([d, cap, isVideo, clampedFps]() {
			std::unique_ptr<Impl::TimerResGuard> timerRes;
			if (isVideo) timerRes.reset(new Impl::TimerResGuard());

			const auto framePeriod = std::chrono::duration_cast<std::chrono::steady_clock::duration>(
				std::chrono::duration<double>(1.0 / clampedFps));
			auto nextDeadline = std::chrono::steady_clock::now();
			int consecutiveEmpty = 0;
			int reconnectAttempt = 0;

			while (!d->stopRequested.load(std::memory_order_acquire)) {
				cv::Mat grabbed;
				if (!cap->read(grabbed) || grabbed.empty()) {
					if (d->stopRequested.load(std::memory_order_acquire)) break;
					if (!isVideo && ++consecutiveEmpty <= 4) {
						std::unique_lock<std::mutex> lk(d->stateMutex);
						d->stopCv.wait_for(lk, std::chrono::milliseconds(15), [d]() {
							return d->stopRequested.load(std::memory_order_acquire);
						});
						continue;
					}

					if (d->enableAutoReconnect) {
						cap->release();
						bool reconnected = false;
						while (!d->stopRequested.load(std::memory_order_acquire)) {
							++reconnectAttempt;
							{
								std::lock_guard<std::mutex> lock(d->stateMutex);
								d->reconnecting = true;
								d->reconnectAttempt = reconnectAttempt;
							}
							d->postWake();

							const int delaySec = (reconnectAttempt == 1) ? 2 : (reconnectAttempt == 2 ? 3 : 5);
							{
								std::unique_lock<std::mutex> lk(d->stateMutex);
								d->stopCv.wait_for(lk, std::chrono::seconds(delaySec), [d]() {
									return d->stopRequested.load(std::memory_order_acquire);
								});
							}
							if (d->stopRequested.load(std::memory_order_acquire)) break;

							CameraManager::CameraOpenResult openRes;
							if (CameraManager::openCamera(*cap, d->reconnectCfg, openRes, &d->stopRequested) &&
								!openRes.firstFrame.empty()) {
								consecutiveEmpty = 0;
								reconnectAttempt = 0;
								{
									std::lock_guard<std::mutex> lock(d->stateMutex);
									d->reconnecting = false;
									d->reconnectAttempt = 0;
									d->statusDetail = openRes.backend;
									d->latestFrame = openRes.firstFrame;
									++d->frameSeq;
								}
								d->yoloCv.notify_one();
								d->postWake();
								reconnected = true;
								break;
							}
							else {
								std::lock_guard<std::mutex> lock(d->stateMutex);
								d->statusDetail = openRes.errorMessage;
							}
						}
						if (reconnected) continue;
						break;
					}

					{
						std::lock_guard<std::mutex> lock(d->stateMutex);
						d->captureEnded = true;
					}
					d->postWake();
					break;
				}
				consecutiveEmpty = 0;

				{
					std::lock_guard<std::mutex> lock(d->stateMutex);
					d->latestFrame = grabbed;
					++d->frameSeq;
				}
				d->yoloCv.notify_one();
				d->postWake();

				if (isVideo) {
					nextDeadline += framePeriod;
					const auto now = std::chrono::steady_clock::now();
					if (nextDeadline + framePeriod * 2 < now) {
						nextDeadline = now;
					}
					else if (nextDeadline > now) {
						std::unique_lock<std::mutex> lk(d->stateMutex);
						d->stopCv.wait_until(lk, nextDeadline, [d]() {
							return d->stopRequested.load(std::memory_order_acquire);
						});
					}
				}
			}
		});

		if (!seedFrame.empty()) {
			d->yoloCv.notify_one();
		}
	}

	void AsyncPipeline::stop() {
		if (m_impl == nullptr) return;
		Impl* d = m_impl;
		d->stopRequested.store(true, std::memory_order_release);
		d->yoloCv.notify_all();
		d->stopCv.notify_all();
		if (d->captureThread.joinable()) d->captureThread.join();
		if (d->yoloThread.joinable()) d->yoloThread.join();
		d->running.store(false, std::memory_order_release);
		d->wakePending.store(false, std::memory_order_release);
	}

	bool AsyncPipeline::isRunning() const {
		return m_impl != nullptr && m_impl->running.load(std::memory_order_acquire);
	}

	void AsyncPipeline::acknowledgeWake() {
		if (m_impl != nullptr) {
			m_impl->wakePending.store(false, std::memory_order_release);
		}
	}

	bool AsyncPipeline::fetchLatest(PipelineFrame& out) {
		if (m_impl == nullptr) return false;
		Impl* d = m_impl;
		// Clear wakePending BEFORE locking stateMutex so no producer wakeup can ever be lost.
		d->wakePending.store(false, std::memory_order_seq_cst);
		std::lock_guard<std::mutex> lock(d->stateMutex);
		out.frame = d->latestFrame;
		out.detFrame = d->latestDetFrame;
		out.boxes = d->latestBoxes;
		out.frameSeq = d->frameSeq;
		out.detSeq = d->detSeq;
		out.detFps = d->detFps;
		out.captureEnded = d->captureEnded;
		out.isVideo = d->isVideo;
		out.reconnecting = d->reconnecting;
		out.reconnectAttempt = d->reconnectAttempt;
		out.statusDetail = d->statusDetail;
		return !out.frame.empty() || out.captureEnded || out.reconnecting;
	}

} // namespace MonitorVision

// ---------------------------------------------------------------------------
// Shared team interface (AppState.h) — Member 1
// ---------------------------------------------------------------------------

std::vector<cv::Rect> detectPeople(const cv::Mat& frame) {
	std::vector<cv::Rect> people;
	if (!g_loaded.load(std::memory_order_acquire) || frame.empty() || frame.type() != CV_8UC3) {
		return people;
	}
	const auto t0 = std::chrono::steady_clock::now();

	// Resize directly into a reusable 640x640 letterbox buffer (avoids full-res square allocation & pad scaling).
	const int side = std::max(frame.cols, frame.rows);
	const float scale = static_cast<float>(side) / MonitorVision::kInputSize;
	const int nw = std::clamp(static_cast<int>(std::lround(frame.cols / scale)), 1, MonitorVision::kInputSize);
	const int nh = std::clamp(static_cast<int>(std::lround(frame.rows / scale)), 1, MonitorVision::kInputSize);

	cv::Mat out;
	{
		std::lock_guard<std::mutex> lock(g_netMutex);
		if (!g_loaded.load(std::memory_order_relaxed)) return people;
		if (g_letterbox.empty() || g_letterbox.cols != MonitorVision::kInputSize || g_letterbox.rows != MonitorVision::kInputSize) {
			g_letterbox = cv::Mat::zeros(MonitorVision::kInputSize, MonitorVision::kInputSize, CV_8UC3);
			g_prevNw = -1;
			g_prevNh = -1;
		}
		if (nw != g_prevNw || nh != g_prevNh) {
			if (nw < MonitorVision::kInputSize) {
				g_letterbox(cv::Rect(nw, 0, MonitorVision::kInputSize - nw, MonitorVision::kInputSize)).setTo(cv::Scalar(0, 0, 0));
			}
			if (nh < MonitorVision::kInputSize) {
				g_letterbox(cv::Rect(0, nh, nw, MonitorVision::kInputSize - nh)).setTo(cv::Scalar(0, 0, 0));
			}
			g_prevNw = nw;
			g_prevNh = nh;
		}
		cv::resize(frame, g_letterbox(cv::Rect(0, 0, nw, nh)), cv::Size(nw, nh), 0, 0, cv::INTER_LINEAR);
		const cv::Mat blob = cv::dnn::blobFromImage(g_letterbox, 1.0 / 255.0, cv::Size(), cv::Scalar(), true, false, CV_32F);
		g_net.setInput(blob);
		out = g_net.forward();
	}

	// YOLOv8 output: [1, 84, 8400] (channel-first) or [1, 8400, 84] (candidate-first).
	if (out.dims != 3) return people;
	const int dim1 = out.size[1];
	const int dim2 = out.size[2];
	const cv::Rect frameRect(0, 0, frame.cols, frame.rows);
	std::vector<cv::Rect> boxes;
	std::vector<float> scores;
	boxes.reserve(32);
	scores.reserve(32);

	const float* base = out.ptr<float>();
	if (dim1 < dim2) {
		// Channel-first [84 x 8400]: scan only the person confidence row directly without transposing 2.8 MB.
		if (dim1 < 4 + MonitorVision::kPersonClassId + 1) return people;
		const float* cxRow = base;
		const float* cyRow = base + dim2;
		const float* wRow = base + 2 * dim2;
		const float* hRow = base + 3 * dim2;
		const float* confRow = base + (4 + MonitorVision::kPersonClassId) * dim2;
		for (int i = 0; i < dim2; ++i) {
			const float conf = confRow[i];
			if (conf < MonitorVision::kConfThreshold) continue;
			const float cx = cxRow[i];
			const float cy = cyRow[i];
			const float bw = wRow[i];
			const float bh = hRow[i];
			cv::Rect box(
				static_cast<int>((cx - bw * 0.5f) * scale),
				static_cast<int>((cy - bh * 0.5f) * scale),
				static_cast<int>(bw * scale),
				static_cast<int>(bh * scale));
			box &= frameRect;
			if (box.width < 8 || box.height < 16) continue;
			boxes.push_back(box);
			scores.push_back(conf);
		}
	}
	else {
		// Candidate-first [8400 x 84] fallback.
		if (dim2 < 4 + MonitorVision::kPersonClassId + 1) return people;
		for (int i = 0; i < dim1; ++i) {
			const float* r = base + static_cast<size_t>(i) * dim2;
			const float conf = r[4 + MonitorVision::kPersonClassId];
			if (conf < MonitorVision::kConfThreshold) continue;
			cv::Rect box(
				static_cast<int>((r[0] - r[2] * 0.5f) * scale),
				static_cast<int>((r[1] - r[3] * 0.5f) * scale),
				static_cast<int>(r[2] * scale),
				static_cast<int>(r[3] * scale));
			box &= frameRect;
			if (box.width < 8 || box.height < 16) continue;
			boxes.push_back(box);
			scores.push_back(conf);
		}
	}

	std::vector<int> keep;
	cv::dnn::NMSBoxes(boxes, scores, MonitorVision::kConfThreshold, MonitorVision::kNmsThreshold, keep);
	people.reserve(keep.size());
	for (int idx : keep) people.push_back(boxes[idx]);

	const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
	g_lastMs.store(ms, std::memory_order_relaxed);
	return people;
}

bool inZone(const cv::Point& foot) {
	const std::vector<cv::Point>& zone = AppState::get().zone;
	if (zone.size() < 3) return false;
	return cv::pointPolygonTest(zone, cv::Point2f(static_cast<float>(foot.x), static_cast<float>(foot.y)), false) >= 0;
}
