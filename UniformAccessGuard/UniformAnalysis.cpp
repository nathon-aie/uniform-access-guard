#include "UniformAnalysis.h"
#include "AppState.h"

#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace UniformAnalysis {

	cv::Mat calcHsvHist(const cv::Mat& bgrRoi) {
		if (bgrRoi.empty()) {
			return cv::Mat();
		}

		cv::Mat bgr3;
		if (bgrRoi.channels() == 3) {
			bgr3 = bgrRoi;
		}
		else if (bgrRoi.channels() == 4) {
			cv::cvtColor(bgrRoi, bgr3, cv::COLOR_BGRA2BGR);
		}
		else if (bgrRoi.channels() == 1) {
			cv::cvtColor(bgrRoi, bgr3, cv::COLOR_GRAY2BGR);
		}
		else {
			return cv::Mat();
		}

		cv::Mat hsv;
		cv::cvtColor(bgr3, hsv, cv::COLOR_BGR2HSV);

		const int channels[] = { 0, 1 };
		const int histSize[] = { kHueBins, kSatBins };
		const float hRanges[] = { 0.0f, 180.0f };
		const float sRanges[] = { 0.0f, 256.0f };
		const float* ranges[] = { hRanges, sRanges };

		cv::Mat hist;
		cv::calcHist(&hsv, 1, channels, cv::Mat(), hist, 2, histSize, ranges, true, false);

		if (cv::sum(hist)[0] > 0.0) {
			cv::normalize(hist, hist, 1.0, 0.0, cv::NORM_L1);
		}
		return hist;
	}

	cv::Rect computeTorsoRect(const cv::Size& frameSize, const cv::Rect& person) {
		if (frameSize.width <= 0 || frameSize.height <= 0 || person.width <= 0 || person.height <= 0) {
			return cv::Rect();
		}

		// Per Uniform_Access_Guard_Plan.pdf Section 2.2:
		// Torso = height 20%-50% (h = 30%), width 25%-75% (w = 50%)
		const int x = person.x + static_cast<int>(std::lround(person.width * 0.25));
		const int y = person.y + static_cast<int>(std::lround(person.height * 0.20));
		const int w = std::max(1, static_cast<int>(std::lround(person.width * 0.50)));
		const int h = std::max(1, static_cast<int>(std::lround(person.height * 0.30)));

		const cv::Rect frameBounds(0, 0, frameSize.width, frameSize.height);
		return cv::Rect(x, y, w, h) & frameBounds;
	}

	cv::Rect computeDefaultTestRect(const cv::Size& imageSize) {
		if (imageSize.width <= 0 || imageSize.height <= 0) {
			return cv::Rect();
		}
		const int x = static_cast<int>(std::lround(imageSize.width * 0.25));
		const int y = static_cast<int>(std::lround(imageSize.height * 0.25));
		const int w = std::max(1, static_cast<int>(std::lround(imageSize.width * 0.50)));
		const int h = std::max(1, static_cast<int>(std::lround(imageSize.height * 0.40)));
		const cv::Rect bounds(0, 0, imageSize.width, imageSize.height);
		return cv::Rect(x, y, w, h) & bounds;
	}

	double compareUniformHist(const cv::Mat& refHist, const cv::Mat& targetHist) {
		if (refHist.empty() || targetHist.empty()) {
			return 0.0;
		}
		if (refHist.rows != targetHist.rows || refHist.cols != targetHist.cols || refHist.type() != targetHist.type()) {
			return 0.0;
		}

		const double dist = cv::compareHist(refHist, targetHist, cv::HISTCMP_BHATTACHARYYA);
		if (std::isnan(dist) || std::isinf(dist)) {
			return 0.0;
		}
		return std::clamp(1.0 - dist, 0.0, 1.0);
	}

	cv::Scalar calcMeanBgr(const cv::Mat& bgrRoi) {
		if (bgrRoi.empty()) {
			return cv::Scalar(180, 180, 180);
		}
		return cv::mean(bgrRoi);
	}

	cv::Scalar calcMeanHsv(const cv::Mat& bgrRoi) {
		if (bgrRoi.empty()) {
			return cv::Scalar(0, 0, 0);
		}
		cv::Mat hsv;
		cv::cvtColor(bgrRoi, hsv, cv::COLOR_BGR2HSV);
		return cv::mean(hsv);
	}

	double calcMeanSatFromHist(const cv::Mat& hist) {
		if (hist.empty() || hist.rows != kHueBins || hist.cols != kSatBins || hist.type() != CV_32FC1) {
			return 0.0;
		}
		double totalWeight = 0.0;
		double weightedSat = 0.0;
		for (int s = 0; s < kSatBins; ++s) {
			double colSum = 0.0;
			for (int h = 0; h < kHueBins; ++h) {
				colSum += static_cast<double>(hist.at<float>(h, s));
			}
			const double satCenter = (static_cast<double>(s) + 0.5) * (256.0 / static_cast<double>(kSatBins));
			weightedSat += colSum * satCenter;
			totalWeight += colSum;
		}
		return (totalWeight > 0.0) ? (weightedSat / totalWeight) : 0.0;
	}

	static cv::Scalar hsvToBgrColor(int h, int s, int v) {
		cv::Mat hsvPx(1, 1, CV_8UC3, cv::Scalar(h, s, v));
		cv::Mat bgrPx;
		cv::cvtColor(hsvPx, bgrPx, cv::COLOR_HSV2BGR);
		const cv::Vec3b bgr = bgrPx.at<cv::Vec3b>(0, 0);
		return cv::Scalar(bgr[0], bgr[1], bgr[2]);
	}

	cv::Scalar estimateMeanBgrFromHist(const cv::Mat& hist) {
		if (hist.empty() || hist.rows != kHueBins || hist.cols != kSatBins || hist.type() != CV_32FC1) {
			return cv::Scalar(210, 214, 220);
		}
		int peakH = 0;
		float bestHueSum = -1.0f;
		for (int h = 0; h < kHueBins; ++h) {
			float sumH = 0.0f;
			for (int s = 0; s < kSatBins; ++s) {
				sumH += hist.at<float>(h, s);
			}
			if (sumH > bestHueSum) {
				bestHueSum = sumH;
				peakH = h;
			}
		}
		const int hueCenter = static_cast<int>((peakH + 0.5) * (180.0 / kHueBins));
		const int meanSat = std::clamp(static_cast<int>(std::lround(calcMeanSatFromHist(hist))), 0, 255);
		return hsvToBgrColor(hueCenter, meanSat, 200);
	}

	cv::Mat renderCompositeHistPreview(const cv::Mat& hist, int width, int height) {
		const int W = std::max(280, width);
		const int H = std::max(180, height);
		cv::Mat canvas(H, W, CV_8UC3, cv::Scalar(250, 251, 253));

		if (hist.empty() || hist.rows != kHueBins || hist.cols != kSatBins || hist.type() != CV_32FC1) {
			cv::rectangle(canvas, cv::Rect(0, 0, W - 1, H - 1), cv::Scalar(215, 220, 228), 1);
			cv::putText(canvas, "Drag ROI on shirt to compute H-S Histogram",
				cv::Point(18, H / 2), cv::FONT_HERSHEY_SIMPLEX, 0.42,
				cv::Scalar(125, 132, 145), 1, cv::LINE_AA);
			return canvas;
		}

		// Layout split:
		//   Left (~60%): Top = Hue Bar Chart (30 bins), Bottom = Saturation Distribution + Mean S Bar
		//   Right (~40%): 2D H-S Heatmap (X = Hue, Y = Saturation)
		const int pad = 8;
		const int gap = 10;
		const int leftW = static_cast<int>((W - 2 * pad - gap) * 0.60);
		const int rightX = pad + leftW + gap;
		const int rightW = W - rightX - pad;

		const int hueHeaderH = 16;
		const int satSectionH = 62;
		const int hueTop = pad + hueHeaderH;
		const int hueH = std::max(40, H - pad - hueTop - satSectionH - 8);
		const int satTop = hueTop + hueH + 10;

		// 1. Compute 1D Hue & 1D Saturation marginal distributions
		std::vector<float> hueMarg(kHueBins, 0.0f);
		std::vector<float> satMarg(kSatBins, 0.0f);
		float maxHue = 0.0f;
		float maxSat = 0.0f;
		float maxCell = 0.0f;
		int peakHueBin = 0;

		for (int h = 0; h < kHueBins; ++h) {
			for (int s = 0; s < kSatBins; ++s) {
				const float val = hist.at<float>(h, s);
				hueMarg[h] += val;
				satMarg[s] += val;
				if (val > maxCell) maxCell = val;
			}
			if (hueMarg[h] > maxHue) {
				maxHue = hueMarg[h];
				peakHueBin = h;
			}
		}
		for (int s = 0; s < kSatBins; ++s) {
			if (satMarg[s] > maxSat) maxSat = satMarg[s];
		}

		const double meanSat = calcMeanSatFromHist(hist);
		const int peakHueDeg = static_cast<int>(std::lround((peakHueBin + 0.5) * (180.0 / kHueBins) * 2.0));

		// --- Panel 1: Hue Bar Chart (30 bins colored by real HSV Hue) ---
		{
			char titleBuf[64];
			std::snprintf(titleBuf, sizeof(titleBuf), "Hue (30 bins, Peak %d deg)", peakHueDeg);
			cv::putText(canvas, titleBuf, cv::Point(pad, pad + 11),
				cv::FONT_HERSHEY_SIMPLEX, 0.36, cv::Scalar(55, 65, 81), 1, cv::LINE_AA);

			cv::Rect chartRect(pad, hueTop, leftW, hueH);
			cv::rectangle(canvas, chartRect, cv::Scalar(255, 255, 255), cv::FILLED);
			cv::rectangle(canvas, chartRect, cv::Scalar(215, 220, 228), 1);

			// Subtle horizontal grid lines
			for (int g = 1; g <= 3; ++g) {
				int gy = hueTop + (hueH * g) / 4;
				cv::line(canvas, cv::Point(pad + 1, gy), cv::Point(pad + leftW - 2, gy),
					cv::Scalar(240, 242, 246), 1);
			}

			const double binW = static_cast<double>(leftW - 4) / static_cast<double>(kHueBins);
			for (int h = 0; h < kHueBins; ++h) {
				const double normVal = (maxHue > 0.0f) ? (hueMarg[h] / maxHue) : 0.0;
				const int barH = static_cast<int>(std::lround(normVal * (hueH - 8)));
				if (barH <= 0) continue;

				const int x1 = pad + 2 + static_cast<int>(std::floor(h * binW));
				const int x2 = std::max(x1 + 1, pad + 2 + static_cast<int>(std::floor((h + 1) * binW)) - 1);
				const int y1 = hueTop + hueH - 2 - barH;
				const int y2 = hueTop + hueH - 2;

				const int hueCenter = static_cast<int>((h + 0.5) * (180.0 / kHueBins));
				const cv::Scalar barColor = hsvToBgrColor(hueCenter, 215, 230);
				cv::rectangle(canvas, cv::Point(x1, y1), cv::Point(x2, y2), barColor, cv::FILLED);
			}
		}

		// --- Panel 2: Saturation Distribution + Mean S Summary Bar ---
		{
			char satBuf[64];
			std::snprintf(satBuf, sizeof(satBuf), "Saturation (Mean S: %.0f / 255)", meanSat);
			cv::putText(canvas, satBuf, cv::Point(pad, satTop + 10),
				cv::FONT_HERSHEY_SIMPLEX, 0.35, cv::Scalar(55, 65, 81), 1, cv::LINE_AA);

			const int barAreaTop = satTop + 15;
			const int barAreaH = 26;
			cv::Rect satRect(pad, barAreaTop, leftW, barAreaH);
			cv::rectangle(canvas, satRect, cv::Scalar(255, 255, 255), cv::FILLED);
			cv::rectangle(canvas, satRect, cv::Scalar(215, 220, 228), 1);

			const int peakHueCv = static_cast<int>((peakHueBin + 0.5) * (180.0 / kHueBins));
			const double sBinW = static_cast<double>(leftW - 4) / static_cast<double>(kSatBins);
			for (int s = 0; s < kSatBins; ++s) {
				const double normVal = (maxSat > 0.0f) ? (satMarg[s] / maxSat) : 0.0;
				const int bh = static_cast<int>(std::lround(normVal * (barAreaH - 4)));
				if (bh <= 0) continue;

				const int x1 = pad + 2 + static_cast<int>(std::floor(s * sBinW));
				const int x2 = std::max(x1 + 1, pad + 2 + static_cast<int>(std::floor((s + 1) * sBinW)) - 1);
				const int y1 = barAreaTop + barAreaH - 2 - bh;
				const int y2 = barAreaTop + barAreaH - 2;

				const int satLevel = static_cast<int>((s + 0.5) * (256.0 / kSatBins));
				cv::rectangle(canvas, cv::Point(x1, y1), cv::Point(x2, y2),
					hsvToBgrColor(peakHueCv, std::clamp(satLevel, 25, 255), 215), cv::FILLED);
			}

			// Mean Saturation horizontal summary meter below the distribution
			const int meterTop = barAreaTop + barAreaH + 5;
			const int meterH = 10;
			cv::Rect meterRect(pad, meterTop, leftW, meterH);
			for (int px = 0; px < leftW; ++px) {
				const int satVal = static_cast<int>((static_cast<double>(px) / std::max(1, leftW - 1)) * 255.0);
				cv::line(canvas, cv::Point(pad + px, meterTop), cv::Point(pad + px, meterTop + meterH - 1),
					hsvToBgrColor(peakHueCv, satVal, 225), 1);
			}
			cv::rectangle(canvas, meterRect, cv::Scalar(180, 188, 198), 1);

			const int meanX = pad + static_cast<int>(std::lround((meanSat / 255.0) * (leftW - 1)));
			cv::line(canvas, cv::Point(meanX, meterTop - 2), cv::Point(meanX, meterTop + meterH + 1),
				cv::Scalar(30, 35, 45), 2);
		}

		// --- Panel 3: 2D H-S Heatmap (X = Hue 30 bins, Y = Saturation 32 bins) ---
		{
			cv::putText(canvas, "2D H-S Heatmap", cv::Point(rightX, pad + 11),
				cv::FONT_HERSHEY_SIMPLEX, 0.36, cv::Scalar(55, 65, 81), 1, cv::LINE_AA);

			const int mapTop = hueTop;
			const int mapH = std::max(60, H - mapTop - pad - 14);
			cv::Rect mapRect(rightX, mapTop, rightW, mapH);

			// Build crisp 32x30 heatmap image (row = high S at top, col = Hue 0..29)
			cv::Mat mapSmall(kSatBins, kHueBins, CV_8UC3, cv::Scalar(18, 20, 26));
			const double denom = (maxCell > 0.0f) ? std::log1p(static_cast<double>(maxCell) * 100.0) : 1.0;

			for (int h = 0; h < kHueBins; ++h) {
				const int hueCenter = static_cast<int>((h + 0.5) * (180.0 / kHueBins));
				for (int s = 0; s < kSatBins; ++s) {
					const float val = hist.at<float>(h, s);
					if (val <= 0.0f) continue;

					// Log-scaled intensity so both primary peaks and secondary spread remain visible
					const double intensity = std::clamp(std::log1p(static_cast<double>(val) * 100.0) / denom, 0.0, 1.0);
					const int satVal = std::clamp(static_cast<int>((s + 0.5) * (256.0 / kSatBins)), 35, 255);
					const int vVal = std::clamp(static_cast<int>(60.0 + intensity * 195.0), 60, 255);
					const cv::Scalar col = hsvToBgrColor(hueCenter, satVal, vVal);

					const int row = (kSatBins - 1) - s; // High saturation at top
					mapSmall.at<cv::Vec3b>(row, h) = cv::Vec3b(
						static_cast<uchar>(col[0]),
						static_cast<uchar>(col[1]),
						static_cast<uchar>(col[2])
					);
				}
			}

			cv::Mat mapResized;
			cv::resize(mapSmall, mapResized, cv::Size(rightW, mapH), 0, 0, cv::INTER_NEAREST);
			mapResized.copyTo(canvas(mapRect));
			cv::rectangle(canvas, mapRect, cv::Scalar(180, 188, 198), 1);

			cv::putText(canvas, "X:Hue  Y:Sat", cv::Point(rightX + 2, mapTop + mapH + 11),
				cv::FONT_HERSHEY_SIMPLEX, 0.33, cv::Scalar(100, 110, 125), 1, cv::LINE_AA);
		}

		return canvas;
	}

	bool saveUniformReference(const std::string& filePath,
		const cv::Mat& refHist,
		double threshold,
		const cv::Scalar& meanBgr) {
		if (filePath.empty() || refHist.empty()) {
			return false;
		}
		try {
			cv::FileStorage fs(filePath, cv::FileStorage::WRITE);
			if (!fs.isOpened()) {
				return false;
			}
			fs << "refHist" << refHist;
			fs << "threshold" << std::clamp(threshold, 0.0, 1.0);
			fs << "meanBgr" << meanBgr;
			fs.release();
			return true;
		}
		catch (const cv::Exception&) {
			return false;
		}
	}

	bool loadUniformReference(const std::string& filePath,
		cv::Mat& outRefHist,
		double& outThreshold,
		cv::Scalar& outMeanBgr) {
		if (filePath.empty()) {
			return false;
		}
		try {
			cv::FileStorage fs(filePath, cv::FileStorage::READ);
			if (!fs.isOpened()) {
				return false;
			}
			cv::Mat loadedHist;
			double loadedThreshold = 0.6;
			cv::Scalar loadedMean(180, 180, 180);

			fs["refHist"] >> loadedHist;
			if (!fs["threshold"].empty()) {
				fs["threshold"] >> loadedThreshold;
			}
			if (!fs["meanBgr"].empty()) {
				fs["meanBgr"] >> loadedMean;
			}
			fs.release();

			if (loadedHist.empty() || loadedHist.rows != kHueBins || loadedHist.cols != kSatBins || loadedHist.type() != CV_32FC1) {
				return false;
			}

			outRefHist = loadedHist;
			outThreshold = std::clamp(loadedThreshold, 0.0, 1.0);
			outMeanBgr = loadedMean;
			return true;
		}
		catch (const cv::Exception&) {
			return false;
		}
	}

} // namespace UniformAnalysis

// --- Shared team interface implementations (from AppState.h / PDF Section 2.1) ---

cv::Mat calcTorsoHist(const cv::Mat& frame, const cv::Rect& person) {
	if (frame.empty() || person.width <= 0 || person.height <= 0) {
		return cv::Mat();
	}
	const cv::Rect torso = UniformAnalysis::computeTorsoRect(frame.size(), person);
	if (torso.width <= 0 || torso.height <= 0) {
		return cv::Mat();
	}
	return UniformAnalysis::calcHsvHist(frame(torso));
}

double uniformScore(const cv::Mat& hist) {
	return UniformAnalysis::compareUniformHist(AppState::get().refHist, hist);
}
