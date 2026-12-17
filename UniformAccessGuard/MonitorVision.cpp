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
#include "ShirtFeatures.h"

#include <opencv2/dnn.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/videoio.hpp>
#if CV_VERSION_MAJOR >= 5
#include <opencv2/geometry/2d.hpp>
#endif
#include <algorithm>
#include <climits>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstring>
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
	std::atomic<bool> g_isSeg{ false };       // model has a mask-prototype output (yolov8n-seg)
	std::vector<cv::String> g_outNames;
	std::mutex g_poseMutex;
	cv::dnn::Net g_poseNet;
	std::atomic<bool> g_poseLoaded{ false };
	std::atomic<double> g_poseMs{ 0.0 };
	constexpr int kPoseInput = 320;
	std::atomic<double> g_lastMs{ 0.0 };
	std::atomic<bool> g_flipH{ false };   // camera view flips (read by the capture thread)
	std::atomic<bool> g_flipV{ false };

	// Palette (BGR) — matches the Form 1 UI tokens (Tailwind slate / green / red / amber / blue).
	const cv::Scalar kGray(184, 163, 148);   // #94A3B8 outside zone
	const cv::Scalar kGreen(94, 197, 34);    // #22C55E authorized
	const cv::Scalar kRed(68, 68, 239);      // #EF4444 wrong uniform
	const cv::Scalar kAmber(11, 158, 245);   // #F59E0B no reference / drafting
	const cv::Scalar kOrange(12, 88, 234);   // #EA580C wrong uniform outside the zone (not alerted)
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
			g_outNames = ok ? g_net.getUnconnectedOutLayersNames() : std::vector<cv::String>();
			g_isSeg.store(ok && g_outNames.size() >= 2, std::memory_order_release);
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
	bool isSegModel() { return g_isSeg.load(std::memory_order_acquire); }

	bool loadPoseModel(const std::vector<unsigned char>& onnxBytes, std::string& errorOut) {
		std::lock_guard<std::mutex> lock(g_poseMutex);
		g_poseLoaded.store(false, std::memory_order_release);
		if (onnxBytes.empty()) { errorOut = "pose model file is empty"; return false; }
		try {
			g_poseNet = cv::dnn::readNetFromONNX(onnxBytes);
			g_poseNet.setPreferableBackend(cv::dnn::DNN_BACKEND_OPENCV);
			g_poseNet.setPreferableTarget(cv::dnn::DNN_TARGET_CPU);
			g_poseLoaded.store(!g_poseNet.empty(), std::memory_order_release);
			return !g_poseNet.empty();
		}
		catch (const cv::Exception& e) {
			errorOut = e.what();
			return false;
		}
	}
	bool isPoseLoaded() { return g_poseLoaded.load(std::memory_order_acquire); }
	double lastPoseMs() { return g_poseMs.load(std::memory_order_relaxed); }

	cv::Rect torsoFromKeypoints(const std::vector<cv::Point3f>& k, const cv::Size& frameSize) {
		constexpr float kConf = 0.5f;
		if (k.size() < 13) return cv::Rect();
		const cv::Point3f &ls = k[5], &rs = k[6], &lh = k[11], &rh = k[12]; // COCO: shoulders 5/6, hips 11/12
		if (ls.z < kConf || rs.z < kConf) return cv::Rect();
		const float sw = std::abs(ls.x - rs.x);
		if (sw < 12.0f) return cv::Rect(); // side-on or tiny: shoulders give no width
		const float xl = std::min(ls.x, rs.x), xr = std::max(ls.x, rs.x);
		const float ys = (ls.y + rs.y) * 0.5f;
		const float yh = (lh.z >= kConf && rh.z >= kConf) ? (lh.y + rh.y) * 0.5f : ys + 1.1f * sw;
		if (yh <= ys) return cv::Rect();
		const cv::Rect t(cvRound(xl + 0.15f * sw), cvRound(ys + 0.12f * (yh - ys)),
			cvRound(0.7f * sw), cvRound(0.73f * (yh - ys)));
		return t & cv::Rect(0, 0, frameSize.width, frameSize.height);
	}

	void setFlip(bool horizontal, bool vertical) {
		g_flipH.store(horizontal, std::memory_order_release);
		g_flipV.store(vertical, std::memory_order_release);
	}
	bool flipHorizontal() { return g_flipH.load(std::memory_order_acquire); }
	bool flipVertical() { return g_flipV.load(std::memory_order_acquire); }

	void applyFlip(cv::Mat& frame) {
		const bool h = flipHorizontal(), v = flipVertical();
		if (frame.empty() || (!h && !v)) return;
		cv::Mat out;
		cv::flip(frame, out, (h && v) ? -1 : (h ? 1 : 0));
		frame = out; // new buffer: never flips a Mat that another thread still shares
	}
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

	static bool feetCutOff(const cv::Size& frameSize, const cv::Rect& box) {
		return box.y + box.height >= frameSize.height - std::max(4, frameSize.height * 3 / 100); // YOLO boxes stop a few px short of the edge
	}

	cv::Rect torsoProbeBox(const cv::Size& frameSize, const cv::Rect& box) {
		if (!feetCutOff(frameSize, box)) return box;
		// computeTorsoRect() takes 20%-50% of a full body. A virtual body starting at 34% with 1.2x the visible
		// height puts that crop at 58%-94% of the visible upper body: below the face, on the shirt.
		return cv::Rect(box.x, box.y + cvRound(box.height * 0.34), box.width, cvRound(box.height * 1.2));
	}

	static double iou(const cv::Rect& a, const cv::Rect& b) {
		const double inter = static_cast<double>((a & b).area());
		const double uni = static_cast<double>(a.area()) + b.area() - inter;
		return uni > 0.0 ? inter / uni : 0.0;
	}

	void PersonTracker::reset() {
		m_tracks.clear();
		m_nextId = 1;
		m_uniqueZoneEntries = 0;
	}

	void PersonTracker::update(std::vector<PersonResult>& results) {
		// Greedy matching on IoU, best pairs first.
		struct Pair { double iou; size_t track; size_t det; };
		std::vector<Pair> pairs;
		for (size_t t = 0; t < m_tracks.size(); ++t) {
			for (size_t d = 0; d < results.size(); ++d) {
				const double v = iou(m_tracks[t].box, results[d].box);
				if (v >= kMinIou) pairs.push_back({ v, t, d });
			}
		}
		std::sort(pairs.begin(), pairs.end(), [](const Pair& a, const Pair& b) { return a.iou > b.iou; });
		std::vector<int> detTrack(results.size(), -1);
		std::vector<bool> trackUsed(m_tracks.size(), false);
		for (const Pair& p : pairs) {
			if (trackUsed[p.track] || detTrack[p.det] >= 0) continue;
			trackUsed[p.track] = true;
			detTrack[p.det] = static_cast<int>(p.track);
		}
		for (size_t t = 0; t < m_tracks.size(); ++t) {
			if (!trackUsed[t]) ++m_tracks[t].missed;
		}
		for (size_t d = 0; d < results.size(); ++d) {
			if (detTrack[d] < 0) {
				Track fresh;
				fresh.id = m_nextId++;
				m_tracks.push_back(fresh);
				detTrack[d] = static_cast<int>(m_tracks.size() - 1);
			}
			Track& tr = m_tracks[static_cast<size_t>(detTrack[d])];
			PersonResult& pr = results[d];
			tr.box = pr.box;
			// Steady shirt box + score on screen: moving average, but jump at once on a big change (new pose).
			if (pr.torsoRect.area() > 0) {
				const cv::Rect2d raw(pr.torsoRect);
				const double jump = std::hypot((raw.x + raw.width / 2) - (tr.torso.x + tr.torso.width / 2),
					(raw.y + raw.height / 2) - (tr.torso.y + tr.torso.height / 2));
				if (tr.torso.area() <= 0 || jump > 0.6 * std::max(raw.width, tr.torso.width)) {
					tr.torso = raw;
				}
				else {
					tr.torso = cv::Rect2d(tr.torso.x + kSmooth * (raw.x - tr.torso.x), tr.torso.y + kSmooth * (raw.y - tr.torso.y),
						tr.torso.width + kSmooth * (raw.width - tr.torso.width), tr.torso.height + kSmooth * (raw.height - tr.torso.height));
				}
				pr.torsoRect = cv::Rect(cvRound(tr.torso.x), cvRound(tr.torso.y), cvRound(tr.torso.width), cvRound(tr.torso.height));
			}
			tr.score = tr.score < 0.0 ? pr.score : tr.score + kSmooth * (pr.score - tr.score);
			pr.score = tr.score;
			tr.missed = 0;
			tr.votes.push_back(pr.uniformOk);
			if (static_cast<int>(tr.votes.size()) > kVoteWindow) tr.votes.erase(tr.votes.begin());
			const int ok = static_cast<int>(std::count(tr.votes.begin(), tr.votes.end(), true));
			pr.uniformOk = ok * 2 >= static_cast<int>(tr.votes.size()); // ties count as OK (benefit of the doubt)
			pr.trackId = tr.id;
			if (pr.inZone && !tr.countedInZone) {
				tr.countedInZone = true;
				++m_uniqueZoneEntries;
			}
		}
		m_tracks.erase(std::remove_if(m_tracks.begin(), m_tracks.end(),
			[](const Track& t) { return t.missed > kMaxMissed; }), m_tracks.end());
	}

	cv::Mat anonymizeForEvidence(const cv::Mat& canvas, const std::vector<PersonResult>& results) {
		cv::Mat out = canvas.clone();
		const cv::Rect frame(0, 0, out.cols, out.rows);
		for (const PersonResult& pr : results) {
			// Head = from the top of the box down to where the torso (shirt) crop starts.
			const cv::Rect torso = pr.torsoRect.area() > 0 ? pr.torsoRect
				: UniformAnalysis::computeTorsoRect(out.size(), torsoProbeBox(out.size(), pr.box));
			cv::Rect head(pr.box.x + pr.box.width / 8, pr.box.y, pr.box.width * 3 / 4, std::max(0, torso.y - pr.box.y));
			head &= frame;
			if (head.width < 4 || head.height < 4) continue;
			const int block = std::max(4, head.width / 8); // ~8 mosaic blocks across the head: not recognisable
			cv::Mat small, roi = out(head);
			cv::resize(roi, small, cv::Size(std::max(1, head.width / block), std::max(1, head.height / block)), 0, 0, cv::INTER_AREA);
			cv::resize(small, roi, head.size(), 0, 0, cv::INTER_NEAREST);
		}
		return out;
	}

	cv::Rect torsoFromMask(const cv::Mat& bodyMask, const cv::Rect& box, const cv::Size& frameSize) {
		if (bodyMask.empty() || bodyMask.size() != box.size()) return cv::Rect();
		const double s = std::min(1.0, 160.0 / std::max(box.width, box.height)); // 160 px is plenty, keeps it < 1 ms
		cv::Mat m;
		cv::resize(bodyMask, m, cv::Size(std::max(1, cvRound(box.width * s)), std::max(1, cvRound(box.height * s))), 0, 0, cv::INTER_NEAREST);
		// Cut by the frame edge (seated / close-up / walking in): extend the body past that edge.
		const int ext = std::max(m.rows, m.cols) / 4; // enough to un-bias the centre, not so much that it sinks to the edge
		const int top = box.y <= 1 ? ext : 0, bottom = box.br().y >= frameSize.height - 1 ? ext : 0;
		const int left = box.x <= 1 ? ext : 0, right = box.br().x >= frameSize.width - 1 ? ext : 0;
		cv::Mat padded;
		cv::copyMakeBorder(m, padded, top, bottom, left, right, cv::BORDER_REPLICATE);
		cv::copyMakeBorder(padded, padded, 1, 1, 1, 1, cv::BORDER_CONSTANT, cv::Scalar(0));
		cv::Mat dist;
		cv::distanceTransform(padded, dist, cv::DIST_L2, 3);
		double r = 0.0;
		cv::minMaxLoc(dist, nullptr, &r);
		if (r * 1.0 / s < 6.0) return cv::Rect();
		// Centre of the "deep" region (>= 85% of the max) instead of the single max pixel: steadier frame to frame.
		cv::Mat deep = dist >= 0.85 * r;
		const cv::Moments mo = cv::moments(deep, true);
		if (mo.m00 <= 0) return cv::Rect();
		const double cx = (mo.m10 / mo.m00 - 1 - left) / s, cy = (mo.m01 / mo.m00 - 1 - top) / s;
		const double side = 1.5 * r / s; // ~3/4 of the trunk width
		cv::Rect t(cvRound(box.x + cx - side / 2), cvRound(box.y + cy - side / 2), cvRound(side), cvRound(side));
		return t & box & cv::Rect(0, 0, frameSize.width, frameSize.height);
	}

	bool touchesZone(const cv::Rect& box, const Silhouette& body, const std::vector<cv::Point>& zone, double& fracOut) {
		fracOut = 0.0;
		if (zone.size() < 3 || box.width <= 0 || box.height <= 0) return false;
		// Rasterise inside the box only: cheap and independent of the frame size.
		std::vector<cv::Point> localZ;
		for (const cv::Point& p : zone) localZ.push_back(p - box.tl());
		cv::Mat zoneMask = cv::Mat::zeros(box.size(), CV_8U);
		cv::fillPoly(zoneMask, std::vector<std::vector<cv::Point>>{ localZ }, cv::Scalar(255));
		cv::polylines(zoneMask, std::vector<std::vector<cv::Point>>{ localZ }, true, cv::Scalar(255), 1); // edge counts as touching
		cv::Mat bodyMask;
		if (body.empty()) {
			bodyMask = cv::Mat(box.size(), CV_8U, cv::Scalar(255));
		}
		else {
			bodyMask = cv::Mat::zeros(box.size(), CV_8U);
			cv::drawContours(bodyMask, body, -1, cv::Scalar(255), cv::FILLED, cv::LINE_8, cv::noArray(), INT_MAX, -box.tl());
		}
		const int area = cv::countNonZero(bodyMask);
		if (area == 0) return false;
		cv::Mat inside;
		cv::bitwise_and(bodyMask, zoneMask, inside);
		const int hit = cv::countNonZero(inside);
		fracOut = static_cast<double>(hit) / area;
		return hit > 0; // any part of the body touching the zone = in zone
	}

	std::vector<PersonResult> evaluatePeople(const cv::Mat& frame, const std::vector<cv::Rect>& boxes, bool hasReference,
		const std::vector<Silhouette>* silhouettes, const std::vector<cv::Rect>* torsoHints) {
		std::vector<PersonResult> results;
		results.reserve(boxes.size());
		const double threshold = AppState::get().threshold;
		const bool useSil = silhouettes != nullptr && silhouettes->size() == boxes.size();
		const cv::Rect frameRect(0, 0, frame.cols, frame.rows);
		for (size_t bi = 0; bi < boxes.size(); ++bi) {
			const cv::Rect box = boxes[bi] & frameRect;
			PersonResult pr;
			pr.box = boxes[bi];
			const bool feetCut = feetCutOff(frame.size(), pr.box);
			pr.foot = feetCut ? cv::Point(pr.box.x + pr.box.width / 2, pr.box.y + pr.box.height / 2)
				: cv::Point(pr.box.x + pr.box.width / 2, pr.box.y + pr.box.height); // marker only
			if (useSil) pr.silhouette = (*silhouettes)[bi];
			pr.inZone = touchesZone(box, pr.silhouette, AppState::get().zone, pr.zoneOverlap);

			// Body mask (box coordinates) so the shirt colour ignores wall / background / neighbours.
			cv::Mat bodyMask;
			if (!pr.silhouette.empty() && box.area() > 0) {
				bodyMask = cv::Mat::zeros(box.size(), CV_8U);
				cv::drawContours(bodyMask, pr.silhouette, -1, cv::Scalar(255), cv::FILLED, cv::LINE_8, cv::noArray(), INT_MAX, -box.tl());
			}
			// Shirt area: from the body mask (middle of the trunk) when there is one, else the box proportions.
			// Only body pixels are measured, so wall / background inside the crop does not count.
			const cv::Rect probe = torsoProbeBox(frame.size(), box);
			// Order: pose keypoints (shoulders/hips) -> deepest point of the body mask -> box proportions.
			cv::Rect torso;
			if (torsoHints != nullptr && torsoHints->size() == boxes.size()) torso = (*torsoHints)[bi] & box;
			// Close-up (body cut by the frame edge) and the pose model cannot find the shoulders: what fills the box is
			// a head / hair, not a shirt. Do not judge it (a guess here = false "wrong uniform" alerts).
			if (torso.area() <= 0 && feetCut && isPoseLoaded()) pr.shirtVisible = false;
			if (torso.area() <= 0) torso = torsoFromMask(bodyMask, box, frame.size());
			if (torso.area() <= 0) torso = UniformAnalysis::computeTorsoRect(frame.size(), probe);
			cv::Mat torsoMask;
			if (!bodyMask.empty() && torso.area() > 0) torsoMask = bodyMask((torso - box.tl()) & cv::Rect(0, 0, box.width, box.height));
			if (torsoMask.size() != torso.size()) torsoMask.release();
			pr.torsoRect = torso;

			if (hasReference && torso.area() > 0 && pr.shirtVisible) {
				// Every visible person is scored (inside and outside the zone); raiseAlert() only acts on inZone ones.
				const ShirtFeatures::Reference& cref = ShirtFeatures::shared();
				if (cref.colour.valid()) {
					// Lighting-tolerant colour (Lab hue angle + brightness, see ShirtFeatures) saved from Form 2.
					pr.score = ShirtFeatures::colourSimilarity(cref.colour, ShirtFeatures::colourSignature(frame(torso), torsoMask));
				}
				else {
					pr.score = uniformScore(calcTorsoHist(frame, probe)); // older reference file: H-S histogram only
				}
				pr.uniformOk = pr.score >= threshold;

				// Logo / printed text / pattern: compare the chest area (torso crop + 15% margin) with the reference.
				const ShirtFeatures::Reference& fref = ShirtFeatures::shared();
				if (fref.valid()) {
					cv::Rect chest = torso;
					chest = cv::Rect(chest.x - chest.width * 15 / 100, chest.y - chest.height * 15 / 100,
						chest.width * 130 / 100, chest.height * 130 / 100) & cv::Rect(0, 0, frame.cols, frame.rows);
					if (chest.area() > 0) {
						const ShirtFeatures::Match fm = ShirtFeatures::compare(fref, frame(chest));
						const ShirtFeatures::Settings& fs = ShirtFeatures::settings();
						pr.logoChecked = fm.logoChecked;
						pr.logoFound = fm.logoFound;
						pr.logoInliers = fm.inliers;
						pr.patternScore = fm.patternScore;
						for (const cv::Point& q : fm.logoQuad) pr.logoQuad.push_back(q + chest.tl());
						// Logo rule only when it could be checked (reference has a logo, person close enough).
						if (fs.requireLogo && fm.logoChecked && !fm.logoFound) pr.uniformOk = false;
						if (fs.requirePattern && fm.patternScore < fs.patternThreshold) pr.uniformOk = false;
					}
				}
			}
			else {
				pr.uniformOk = true; // no reference shirt yet (or no visible torso): nothing to judge, never a violation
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
		char label[80];
		for (const PersonResult& pr : results) {
			cv::Scalar color = kGray;
			if (!pr.inZone && !opt.hasReference) {
				std::snprintf(label, sizeof(label), "Outside");
			}
			else if (!pr.inZone && pr.shirtVisible) {
				// Outside the restricted zone: shirt is still checked, shown but never alerted.
				color = pr.uniformOk ? kGreen : kOrange;
				std::snprintf(label, sizeof(label), pr.uniformOk ? "OUT OK %.2f" : "OUT WRONG %.2f", pr.score);
			}
			else if (!opt.hasReference) {
				color = kAmber;
				std::snprintf(label, sizeof(label), "No reference");
			}
			else if (!pr.shirtVisible) {
				color = kAmber;
				std::snprintf(label, sizeof(label), "SHIRT NOT VISIBLE"); // in the zone, shirt cannot be checked yet
			}
			else if (pr.uniformOk) {
				color = kGreen;
				std::snprintf(label, sizeof(label), "Authorized %.2f", pr.score);
			}
			else {
				color = kRed;
				std::snprintf(label, sizeof(label), "ALERT %.2f", pr.score);
			}

			if (pr.trackId > 0) {
				// Stable person number in front of the verdict, e.g. "#3 ALERT 0.31".
				char tmp[80];
				std::snprintf(tmp, sizeof(tmp), "#%d %s", pr.trackId, label);
				std::snprintf(label, sizeof(label), "%s", tmp);
			}
			if (pr.logoChecked) {
				// Append the logo verdict so the operator sees WHY a shirt passed or failed.
				const size_t used = std::strlen(label);
				std::snprintf(label + used, sizeof(label) - used, pr.logoFound ? " +LOGO" : " -LOGO");
			}
			if (pr.logoQuad.size() == 4) {
				cv::polylines(canvas, pr.logoQuad, true, kWhite, std::max(1, stroke - 1), cv::LINE_AA);
			}
			cv::rectangle(canvas, pr.box, color, stroke, cv::LINE_AA);
			if (!pr.silhouette.empty()) {
				cv::polylines(canvas, pr.silhouette, true, color, std::max(1, stroke - 1), cv::LINE_AA); // body outline used for the zone test
			}
			if ((pr.inZone || opt.hasReference) && pr.shirtVisible) {
				const cv::Rect shown = pr.torsoRect.area() > 0 ? pr.torsoRect
					: UniformAnalysis::computeTorsoRect(canvas.size(), torsoProbeBox(canvas.size(), pr.box));
				drawDashedRect(canvas, shown, color, std::max(1, stroke - 1));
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
		std::vector<Silhouette> latestSilhouettes;
		std::vector<cv::Rect> latestTorsos;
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
			d->latestSilhouettes.clear();
			d->latestTorsos.clear();
			d->detSeq = 0;
			d->detFps = 0.0;
			d->captureEnded = false;
			d->isVideo = isVideo;
			d->reconnecting = false;
			d->reconnectAttempt = 0;
			d->statusDetail.clear();
			d->enableAutoReconnect = (!isVideo && reconnectConfig != nullptr);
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

				std::vector<Silhouette> sils;
				std::vector<cv::Rect> torsos;
				std::vector<cv::Rect> boxes = detectPeopleWithMasks(workFrame, &sils, &torsos);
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
					d->latestSilhouettes = std::move(sils);
					d->latestTorsos = std::move(torsos);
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
				applyFlip(grabbed); // flip before YOLO (outside the lock) so boxes, zone and display share one orientation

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
		out.silhouettes = d->latestSilhouettes;
		out.torsoHints = d->latestTorsos;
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
	return MonitorVision::detectPeopleWithMasks(frame, nullptr);
}

std::vector<cv::Rect> MonitorVision::detectPeopleWithMasks(const cv::Mat& frame, std::vector<Silhouette>* silhouettes,
	std::vector<cv::Rect>* torsoHints) {
	std::vector<cv::Rect> people;
	if (silhouettes != nullptr) silhouettes->clear();
	if (torsoHints != nullptr) torsoHints->clear();
	if (!g_loaded.load(std::memory_order_acquire) || frame.empty() || frame.type() != CV_8UC3) {
		return people;
	}
	const auto t0 = std::chrono::steady_clock::now();

	// Resize directly into a reusable 640x640 letterbox buffer (avoids full-res square allocation & pad scaling).
	const int side = std::max(frame.cols, frame.rows);
	const float scale = static_cast<float>(side) / MonitorVision::kInputSize;
	const int nw = std::clamp(static_cast<int>(std::lround(frame.cols / scale)), 1, MonitorVision::kInputSize);
	const int nh = std::clamp(static_cast<int>(std::lround(frame.rows / scale)), 1, MonitorVision::kInputSize);

	cv::Mat out, protos;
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
		if (g_isSeg.load(std::memory_order_relaxed)) {
			std::vector<cv::Mat> outs;
			g_net.forward(outs, g_outNames);
			for (const cv::Mat& o : outs) {
				if (o.dims == 3) out = o;          // [1, 116, 8400] boxes + classes + 32 mask coefficients
				else if (o.dims == 4) protos = o;  // [1, 32, 160, 160] mask prototypes
			}
		}
		else {
			out = g_net.forward();
		}
	}

	// YOLOv8 output: [1, 84, 8400] (channel-first) or [1, 8400, 84] (candidate-first).
	if (out.dims != 3) return people;
	const int dim1 = out.size[1];
	const int dim2 = out.size[2];
	const cv::Rect frameRect(0, 0, frame.cols, frame.rows);
	std::vector<cv::Rect> boxes;
	std::vector<float> scores;
	std::vector<int> candidate;   // column of each box in `out` (to fetch its mask coefficients)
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
			candidate.push_back(i);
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
			candidate.push_back(-1); // candidate-first layout: masks not supported
		}
	}

	std::vector<int> keep;
	cv::dnn::NMSBoxes(boxes, scores, MonitorVision::kConfThreshold, MonitorVision::kNmsThreshold, keep);
	people.reserve(keep.size());
	for (int idx : keep) people.push_back(boxes[idx]);

	// Instance masks (YOLOv8-seg): mask = sigmoid(coefficients . prototypes) > 0.5, i.e. the dot product > 0.
	// Evaluated on the 160x160 prototype grid inside the box only, then scaled to the box in frame pixels.
	const bool haveMasks = silhouettes != nullptr && !protos.empty() && protos.dims == 4 && protos.size[1] == 32 &&
		out.dims == 3 && out.size[1] >= 4 + 80 + 32 && out.size[1] < out.size[2];
	if (silhouettes != nullptr) silhouettes->resize(people.size());
	if (haveMasks) {
		const int ph = protos.size[2], pw = protos.size[3];
		const float* P = protos.ptr<float>();
		const float* base = out.ptr<float>();
		const int nCand = out.size[2];
		const float protoScale = static_cast<float>(MonitorVision::kInputSize) / pw; // letterbox px per prototype cell
		for (size_t k = 0; k < keep.size(); ++k) {
			const int col = candidate[keep[k]];
			const cv::Rect& b = people[k];
			if (col < 0 || b.area() <= 0) continue;
			float coef[32];
			for (int c = 0; c < 32; ++c) coef[c] = base[static_cast<size_t>(4 + 80 + c) * nCand + col];
			const float cell = scale * protoScale; // frame px per prototype cell
			const cv::Rect pr = cv::Rect(static_cast<int>(std::floor(b.x / cell)), static_cast<int>(std::floor(b.y / cell)),
				static_cast<int>(std::ceil(b.br().x / cell)) - static_cast<int>(std::floor(b.x / cell)),
				static_cast<int>(std::ceil(b.br().y / cell)) - static_cast<int>(std::floor(b.y / cell))) & cv::Rect(0, 0, pw, ph);
			if (pr.area() <= 0) continue;
			cv::Mat logit(pr.size(), CV_32F);
			for (int y = 0; y < pr.height; ++y) {
				float* row = logit.ptr<float>(y);
				for (int x = 0; x < pr.width; ++x) {
					const size_t off = static_cast<size_t>(pr.y + y) * pw + (pr.x + x);
					float v = 0.0f;
					for (int c = 0; c < 32; ++c) v += coef[c] * P[static_cast<size_t>(c) * ph * pw + off];
					row[x] = v;
				}
			}
			// Prototype cells -> frame pixels, then keep the part inside the person box.
			const cv::Rect prFrame(cvRound(pr.x * cell), cvRound(pr.y * cell), std::max(1, cvRound(pr.width * cell)), std::max(1, cvRound(pr.height * cell)));
			cv::Mat up;
			cv::resize(logit, up, prFrame.size(), 0, 0, cv::INTER_LINEAR);
			cv::Mat mask = cv::Mat::zeros(b.size(), CV_8U);
			const cv::Rect overlap = prFrame & b;
			if (overlap.area() <= 0) continue;
			cv::Mat bin;
			cv::threshold(up(overlap - prFrame.tl()), bin, 0.0, 255.0, cv::THRESH_BINARY);
			bin.convertTo(mask(overlap - b.tl()), CV_8U);
			std::vector<std::vector<cv::Point>> contours;
			cv::findContours(mask, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE, b.tl());
			const double minArea = 0.005 * b.area(); // drop specks, keep separated limbs
			for (auto& c : contours) {
				if (cv::contourArea(c) >= minArea) (*silhouettes)[k].push_back(std::move(c));
			}
		}
	}

	const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
	g_lastMs.store(ms, std::memory_order_relaxed);

	// Pose pass (small 320 px input): shoulders/hips per person, matched to the boxes above by IoU.
	if (torsoHints != nullptr) torsoHints->assign(people.size(), cv::Rect());
	if (torsoHints != nullptr && !people.empty() && g_poseLoaded.load(std::memory_order_acquire)) {
		const auto p0 = std::chrono::steady_clock::now();
		const float ps = static_cast<float>(side) / kPoseInput;
		const int pw = std::clamp(static_cast<int>(std::lround(frame.cols / ps)), 1, kPoseInput);
		const int ph = std::clamp(static_cast<int>(std::lround(frame.rows / ps)), 1, kPoseInput);
		cv::Mat lb = cv::Mat::zeros(kPoseInput, kPoseInput, CV_8UC3);
		cv::resize(frame, lb(cv::Rect(0, 0, pw, ph)), cv::Size(pw, ph), 0, 0, cv::INTER_AREA);
		cv::Mat pout;
		{
			std::lock_guard<std::mutex> lock(g_poseMutex);
			if (g_poseLoaded.load(std::memory_order_relaxed)) {
				g_poseNet.setInput(cv::dnn::blobFromImage(lb, 1.0 / 255.0, cv::Size(), cv::Scalar(), true, false, CV_32F));
				pout = g_poseNet.forward();
			}
		}
		// [1, 56, N]: cx cy w h conf, then 17 x (x, y, visibility) in letterbox pixels.
		if (pout.dims == 3 && pout.size[1] == 56 && pout.size[1] < pout.size[2]) {
			const int n = pout.size[2];
			const float* P = pout.ptr<float>();
			std::vector<cv::Rect> pBoxes;
			std::vector<float> pScores;
			std::vector<int> pCols;
			for (int i = 0; i < n; ++i) {
				const float conf = P[4 * n + i];
				if (conf < 0.3f) continue;
				pBoxes.emplace_back(cvRound((P[i] - P[2 * n + i] * 0.5f) * ps), cvRound((P[n + i] - P[3 * n + i] * 0.5f) * ps),
					cvRound(P[2 * n + i] * ps), cvRound(P[3 * n + i] * ps));
				pScores.push_back(conf);
				pCols.push_back(i);
			}
			std::vector<int> pKeep;
			cv::dnn::NMSBoxes(pBoxes, pScores, 0.3f, MonitorVision::kNmsThreshold, pKeep);
			for (size_t k = 0; k < people.size(); ++k) {
				int best = -1;
				double bestIou = 0.3;
				for (int j : pKeep) {
					const double inter = (people[k] & pBoxes[j]).area();
					const double v = inter / (people[k].area() + pBoxes[j].area() - inter);
					if (v > bestIou) { bestIou = v; best = j; }
				}
				if (best < 0) continue;
				std::vector<cv::Point3f> kp(17);
				for (int q = 0; q < 17; ++q) {
					const int col = pCols[best];
					kp[q] = cv::Point3f(P[(5 + 3 * q) * n + col] * ps, P[(6 + 3 * q) * n + col] * ps, P[(7 + 3 * q) * n + col]);
				}
				(*torsoHints)[k] = MonitorVision::torsoFromKeypoints(kp, frame.size()) & people[k];
			}
		}
		g_poseMs.store(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - p0).count(), std::memory_order_relaxed);
	}
	return people;
}

bool inZone(const cv::Point& foot) {
	const std::vector<cv::Point>& zone = AppState::get().zone;
	if (zone.size() < 3) return false;
	return cv::pointPolygonTest(zone, cv::Point2f(static_cast<float>(foot.x), static_cast<float>(foot.y)), false) >= 0;
}
