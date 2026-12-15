#include "MonitorVision.h"
#include "AppState.h"
#include "UniformAnalysis.h"

#include <opencv2/dnn.hpp>
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

namespace {
	cv::dnn::Net g_net;
	bool g_loaded = false;
	double g_lastMs = 0.0;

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
		g_loaded = false;
		if (onnxBytes.empty()) {
			errorOut = "model file is empty";
			return false;
		}
		try {
			g_net = cv::dnn::readNetFromONNX(onnxBytes);
			g_net.setPreferableBackend(cv::dnn::DNN_BACKEND_OPENCV);
			g_net.setPreferableTarget(cv::dnn::DNN_TARGET_CPU);
			g_loaded = !g_net.empty();
			if (!g_loaded) errorOut = "readNetFromONNX returned an empty network";
		}
		catch (const cv::Exception& e) {
			errorOut = e.what();
		}
		return g_loaded;
	}

	bool isModelLoaded() { return g_loaded; }
	double lastInferenceMs() { return g_lastMs; }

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

		// 1) Restricted zone: translucent fill + outline + title chip
		const std::vector<cv::Point>& zone = AppState::get().zone;
		if (zone.size() >= 3) {
			cv::Mat tint = canvas.clone();
			cv::fillPoly(tint, std::vector<std::vector<cv::Point>>{ zone }, kZone, cv::LINE_AA);
			cv::addWeighted(tint, 0.18, canvas, 0.82, 0.0, canvas);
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

} // namespace MonitorVision

// ---------------------------------------------------------------------------
// Shared team interface (AppState.h) — Member 1
// ---------------------------------------------------------------------------

std::vector<cv::Rect> detectPeople(const cv::Mat& frame) {
	std::vector<cv::Rect> people;
	if (!g_loaded || frame.empty() || frame.type() != CV_8UC3) {
		return people;
	}
	const auto t0 = std::chrono::steady_clock::now();

	// Letterbox to a square (pad right/bottom) so YOLO keeps the aspect ratio.
	const int side = std::max(frame.cols, frame.rows);
	cv::Mat square = cv::Mat::zeros(side, side, CV_8UC3);
	frame.copyTo(square(cv::Rect(0, 0, frame.cols, frame.rows)));
	const cv::Mat blob = cv::dnn::blobFromImage(square, 1.0 / 255.0,
		cv::Size(MonitorVision::kInputSize, MonitorVision::kInputSize), cv::Scalar(), true, false);
	g_net.setInput(blob);
	cv::Mat out = g_net.forward();

	// YOLOv8 output: [1, 84, 8400] -> rows = candidates, cols = cx, cy, w, h, 80 class scores
	if (out.dims != 3) return people;
	cv::Mat preds(out.size[1], out.size[2], CV_32F, out.ptr<float>());
	if (preds.rows < preds.cols) preds = preds.t();
	if (preds.cols < 4 + MonitorVision::kPersonClassId + 1) return people;

	const float scale = static_cast<float>(side) / MonitorVision::kInputSize;
	const cv::Rect frameRect(0, 0, frame.cols, frame.rows);
	std::vector<cv::Rect> boxes;
	std::vector<float> scores;
	for (int i = 0; i < preds.rows; ++i) {
		const float* r = preds.ptr<float>(i);
		const float conf = r[4 + MonitorVision::kPersonClassId];
		if (conf < MonitorVision::kConfThreshold) continue;
		cv::Rect box(static_cast<int>((r[0] - r[2] * 0.5f) * scale), static_cast<int>((r[1] - r[3] * 0.5f) * scale),
			static_cast<int>(r[2] * scale), static_cast<int>(r[3] * scale));
		box &= frameRect;
		if (box.width < 8 || box.height < 16) continue;
		boxes.push_back(box);
		scores.push_back(conf);
	}

	std::vector<int> keep;
	cv::dnn::NMSBoxes(boxes, scores, MonitorVision::kConfThreshold, MonitorVision::kNmsThreshold, keep);
	for (int idx : keep) people.push_back(boxes[idx]);

	g_lastMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
	return people;
}

bool inZone(const cv::Point& foot) {
	const std::vector<cv::Point>& zone = AppState::get().zone;
	if (zone.size() < 3) return false;
	return cv::pointPolygonTest(zone, cv::Point2f(static_cast<float>(foot.x), static_cast<float>(foot.y)), false) >= 0;
}
