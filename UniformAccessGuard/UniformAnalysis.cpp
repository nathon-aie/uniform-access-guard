#include "UniformAnalysis.h"
#include "AppState.h"

#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace {
	// cv::FileStorage opens paths in the ANSI code page, so Thai folders fail; go through memory + _wfopen instead.
	std::wstring widenUtf8(const std::string& utf8) {
		const int n = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
		std::wstring w(n > 0 ? n - 1 : 0, L'\0');
		if (n > 1) MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, &w[0], n);
		return w;
	}
	bool readAll(const std::string& pathUtf8, std::string& out) {
		FILE* f = nullptr;
		if (_wfopen_s(&f, widenUtf8(pathUtf8).c_str(), L"rb") != 0 || f == nullptr) return false;
		char buf[65536];
		for (size_t n; (n = std::fread(buf, 1, sizeof(buf), f)) > 0;) out.append(buf, n);
		std::fclose(f);
		return true;
	}
	bool writeAll(const std::string& pathUtf8, const std::string& data) {
		FILE* f = nullptr;
		if (_wfopen_s(&f, widenUtf8(pathUtf8).c_str(), L"wb") != 0 || f == nullptr) return false;
		const bool ok = std::fwrite(data.data(), 1, data.size(), f) == data.size();
		return (std::fclose(f) == 0) && ok;
	}
}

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

	// Applies circular smoothing along Hue (periodic 0..29) and linear smoothing along Saturation (0..31)
	// so minor webcam white-balance and exposure shifts do not cause sharp bin cliff drop-offs.
	static cv::Mat smoothHsvHist(const cv::Mat& hist, double sigmaH, double sigmaS) {
		if (hist.empty() || hist.rows != kHueBins || hist.cols != kSatBins || hist.type() != CV_32FC1) {
			return cv::Mat();
		}

		// Pad Hue circularly (top/bottom wrap around 0 <-> 29) and Saturation by clamping
		const int padH = std::max(1, static_cast<int>(std::ceil(sigmaH * 3.0)));
		const int padS = std::max(1, static_cast<int>(std::ceil(sigmaS * 3.0)));
		cv::Mat padded(kHueBins + 2 * padH, kSatBins + 2 * padS, CV_32FC1, cv::Scalar(0));

		for (int r = 0; r < padded.rows; ++r) {
			int srcH = (r - padH) % kHueBins;
			if (srcH < 0) srcH += kHueBins;
			for (int c = 0; c < padded.cols; ++c) {
				const int srcS = std::clamp(c - padS, 0, kSatBins - 1);
				padded.at<float>(r, c) = hist.at<float>(srcH, srcS);
			}
		}

		const int kH = 2 * padH + 1;
		const int kS = 2 * padS + 1;
		cv::Mat blurred;
		cv::GaussianBlur(padded, blurred, cv::Size(kS, kH), sigmaS, sigmaH, cv::BORDER_REPLICATE);

		cv::Mat result = blurred(cv::Rect(padS, padH, kSatBins, kHueBins)).clone();
		const double total = cv::sum(result)[0];
		if (total > 0.0) {
			cv::normalize(result, result, 1.0, 0.0, cv::NORM_L1);
		}
		return result;
	}

	// Pure C++ 2-pass 3-4 Chamfer distance transform (portable across OpenCV 4.x and 5.x).
	// Returns the deepest interior pixel of a binary mask and its approximate Euclidean radius.
	static void findDeepestMaskPoint(const cv::Mat& compMask, cv::Point& outCenter, double& outMaxRadius) {
		const int H = compMask.rows;
		const int W = compMask.cols;
		outCenter = cv::Point(W / 2, H / 2);
		outMaxRadius = 0.0;
		if (H <= 0 || W <= 0) {
			return;
		}

		const int INF = (H + W) * 4;
		std::vector<int> dist(static_cast<size_t>(H) * static_cast<size_t>(W), 0);
		for (int y = 0; y < H; ++y) {
			const uchar* row = compMask.ptr<uchar>(y);
			for (int x = 0; x < W; ++x) {
				if (row[x] != 0) {
					// Treat image borders slightly inside so shirts touching bottom edge stay valid
					dist[static_cast<size_t>(y) * W + x] = (x == 0 || y == 0 || x == W - 1 || y == H - 1) ? 3 : INF;
				}
			}
		}

		// Forward pass
		for (int y = 1; y < H; ++y) {
			for (int x = 1; x < W - 1; ++x) {
				int& d = dist[static_cast<size_t>(y) * W + x];
				if (d == 0) continue;
				d = std::min(d, dist[static_cast<size_t>(y - 1) * W + x] + 3);
				d = std::min(d, dist[static_cast<size_t>(y) * W + (x - 1)] + 3);
				d = std::min(d, dist[static_cast<size_t>(y - 1) * W + (x - 1)] + 4);
				d = std::min(d, dist[static_cast<size_t>(y - 1) * W + (x + 1)] + 4);
			}
		}

		// Backward pass + track maximum
		int bestD = 0;
		for (int y = H - 2; y >= 0; --y) {
			for (int x = W - 2; x >= 1; --x) {
				int& d = dist[static_cast<size_t>(y) * W + x];
				if (d == 0) continue;
				d = std::min(d, dist[static_cast<size_t>(y + 1) * W + x] + 3);
				d = std::min(d, dist[static_cast<size_t>(y) * W + (x + 1)] + 3);
				d = std::min(d, dist[static_cast<size_t>(y + 1) * W + (x + 1)] + 4);
				d = std::min(d, dist[static_cast<size_t>(y + 1) * W + (x - 1)] + 4);
				if (d > bestD) {
					bestD = d;
					outCenter = cv::Point(x, y);
				}
			}
		}
		outMaxRadius = static_cast<double>(bestD) / 3.0;
	}

	// Expands an interior rectangle from the deepest point of a binary shirt mask while maintaining >= minFill density.
	static cv::Rect extractInteriorMaskRect(const cv::Mat& compMask, const cv::Point& center, double maxRadius, double minFill) {
		const int W = compMask.cols;
		const int H = compMask.rows;
		if (W <= 0 || H <= 0) {
			return cv::Rect();
		}

		// Integral image for O(1) area-fill queries
		cv::Mat bin01;
		cv::compare(compMask, 0, bin01, cv::CMP_GT);
		bin01 /= 255;
		cv::Mat integral;
		cv::integral(bin01, integral, CV_32S);

		auto rectFill = [&](int x1, int y1, int x2, int y2) -> double {
			if (x2 <= x1 || y2 <= y1) return 0.0;
			const int sum = integral.at<int>(y2, x2)
				- integral.at<int>(y1, x2)
				- integral.at<int>(y2, x1)
				+ integral.at<int>(y1, x1);
			return static_cast<double>(sum) / static_cast<double>((x2 - x1) * (y2 - y1));
		};

		// Start from the inscribed square inside the distance-transform circle (guaranteed ~100% shirt pixels)
		const int initHalf = std::max(4, static_cast<int>(std::floor(maxRadius * 0.70)));
		int x1 = std::clamp(center.x - initHalf, 0, W - 1);
		int y1 = std::clamp(center.y - initHalf, 0, H - 1);
		int x2 = std::clamp(center.x + initHalf, x1 + 1, W);
		int y2 = std::clamp(center.y + initHalf, y1 + 1, H);

		// Greedily grow each side outward while keeping high shirt-pixel purity (>= minFill)
		const int step = std::max(2, static_cast<int>(std::lround(maxRadius * 0.15)));
		bool grew = true;
		while (grew) {
			grew = false;
			if (x1 - step >= 0 && rectFill(x1 - step, y1, x2, y2) >= minFill) {
				x1 -= step;
				grew = true;
			}
			if (x2 + step <= W && rectFill(x1, y1, x2 + step, y2) >= minFill) {
				x2 += step;
				grew = true;
			}
			if (y1 - step >= 0 && rectFill(x1, y1 - step, x2, y2) >= minFill) {
				y1 -= step;
				grew = true;
			}
			if (y2 + step <= H && rectFill(x1, y1, x2, y2 + step) >= minFill) {
				y2 += step;
				grew = true;
			}
		}

		return cv::Rect(x1, y1, x2 - x1, y2 - y1);
	}

	// Computes fraction of histogram mass with clear color saturation (S >= 64, i.e., bin s >= 8).
	static double calcChromaticFraction(const cv::Mat& hist) {
		if (hist.empty() || hist.rows != kHueBins || hist.cols != kSatBins || hist.type() != CV_32FC1) {
			return 0.0;
		}
		constexpr int kChromaticStartBin = 8; // S >= 64 out of 256
		double total = 0.0;
		double chrom = 0.0;
		for (int h = 0; h < kHueBins; ++h) {
			for (int s = 0; s < kSatBins; ++s) {
				const double v = static_cast<double>(hist.at<float>(h, s));
				total += v;
				if (s >= kChromaticStartBin) {
					chrom += v;
				}
			}
		}
		return (total > 0.0) ? (chrom / total) : 0.0;
	}

	// Computes circularly-smoothed 1D Hue marginal over chromatic bins (S >= 64) for lighting-robust hue matching.
	static cv::Mat calcSmoothedChromaticHue(const cv::Mat& hist, double sigmaH) {
		constexpr int kChromaticStartBin = 8;
		cv::Mat hue1d(kHueBins, 1, CV_32FC1, cv::Scalar(0));
		for (int h = 0; h < kHueBins; ++h) {
			float sumS = 0.0f;
			for (int s = kChromaticStartBin; s < kSatBins; ++s) {
				sumS += hist.at<float>(h, s);
			}
			hue1d.at<float>(h, 0) = sumS;
		}

		const int padH = std::max(1, static_cast<int>(std::ceil(sigmaH * 3.0)));
		cv::Mat padded(kHueBins + 2 * padH, 1, CV_32FC1, cv::Scalar(0));
		for (int r = 0; r < padded.rows; ++r) {
			int srcH = (r - padH) % kHueBins;
			if (srcH < 0) srcH += kHueBins;
			padded.at<float>(r, 0) = hue1d.at<float>(srcH, 0);
		}

		cv::Mat blurred;
		cv::GaussianBlur(padded, blurred, cv::Size(1, 2 * padH + 1), 0.0, sigmaH, cv::BORDER_REPLICATE);
		cv::Mat result = blurred(cv::Rect(0, padH, 1, kHueBins)).clone();
		if (cv::sum(result)[0] > 0.0) {
			cv::normalize(result, result, 1.0, 0.0, cv::NORM_L1);
		}
		return result;
	}

	// Builds a lighting-tolerant 2D backprojection lookup table from refHist.
	static cv::Mat buildBackProjectHist(const cv::Mat& refHist) {
		cv::Mat bp2d = smoothHsvHist(refHist, 1.8, 3.6);
		if (bp2d.empty()) {
			return cv::Mat();
		}
		cv::normalize(bp2d, bp2d, 0.0, 1.0, cv::NORM_MINMAX);

		// For clearly colored uniforms, also allow higher-saturation shifts under dim lighting
		// (dimming room lights increases S on dark fabrics while preserving Hue).
		if (calcChromaticFraction(refHist) >= 0.55) {
			cv::Mat hue1d = calcSmoothedChromaticHue(refHist, 2.2);
			cv::normalize(hue1d, hue1d, 0.0, 1.0, cv::NORM_MINMAX);
			const double refMeanS = calcMeanSatFromHist(refHist);
			const int minSatBin = std::clamp(static_cast<int>(std::floor((refMeanS * 0.65) / 8.0)), 8, kSatBins - 1);

			for (int h = 0; h < kHueBins; ++h) {
				const float hVal = hue1d.at<float>(h, 0);
				for (int s = minSatBin; s < kSatBins; ++s) {
					bp2d.at<float>(h, s) = std::max(bp2d.at<float>(h, s), hVal * 0.78f);
				}
			}
		}

		cv::normalize(bp2d, bp2d, 0.0, 255.0, cv::NORM_MINMAX);
		return bp2d;
	}

	cv::Rect findBestUniformRoi(const cv::Mat& bgrImage,
		const cv::Mat& refHist,
		bool* outFoundMatch) {
		if (outFoundMatch != nullptr) {
			*outFoundMatch = false;
		}
		if (bgrImage.empty()) {
			return cv::Rect();
		}
		const cv::Rect fallback = computeDefaultTestRect(bgrImage.size());
		if (refHist.empty() || refHist.rows != kHueBins || refHist.cols != kSatBins || refHist.type() != CV_32FC1) {
			return fallback;
		}

		// Work on a downscaled copy (max side 480px) for fast & noise-resistant backprojection
		const int maxDim = std::max(bgrImage.cols, bgrImage.rows);
		const double workScale = (maxDim > 480) ? (480.0 / static_cast<double>(maxDim)) : 1.0;
		cv::Mat workBgr;
		if (workScale < 1.0) {
			cv::resize(bgrImage, workBgr, cv::Size(), workScale, workScale, cv::INTER_AREA);
		}
		else {
			workBgr = bgrImage;
		}

		cv::Mat hsv;
		cv::cvtColor(workBgr, hsv, cv::COLOR_BGR2HSV);

		// Build lighting-tolerant backprojection table (handles bright & dim lighting)
		cv::Mat bpHist = buildBackProjectHist(refHist);

		const int channels[] = { 0, 1 };
		const float hRanges[] = { 0.0f, 180.0f };
		const float sRanges[] = { 0.0f, 256.0f };
		const float* ranges[] = { hRanges, sRanges };

		cv::Mat backproj;
		cv::calcBackProject(&hsv, 1, channels, bpHist, backproj, ranges, 1.0, true);

		// Smooth probability map and extract coherent shirt blobs
		cv::GaussianBlur(backproj, backproj, cv::Size(5, 5), 0.0);

		cv::Mat mask;
		cv::threshold(backproj, mask, 60, 255, cv::THRESH_BINARY);

		const cv::Mat openKernel = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(5, 5));
		const cv::Mat closeKernel = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(9, 9));
		cv::morphologyEx(mask, mask, cv::MORPH_OPEN, openKernel);
		cv::morphologyEx(mask, mask, cv::MORPH_CLOSE, closeKernel);

		cv::Mat labels, stats, centroids;
		const int numLabels = cv::connectedComponentsWithStats(mask, labels, stats, centroids, 8, CV_32S);
		if (numLabels <= 1) {
			return fallback;
		}

		// Rank foreground components (label 1..numLabels-1) by pixel area descending
		std::vector<std::pair<int, int>> ranked;
		ranked.reserve(static_cast<size_t>(numLabels - 1));
		for (int lbl = 1; lbl < numLabels; ++lbl) {
			ranked.emplace_back(stats.at<int>(lbl, cv::CC_STAT_AREA), lbl);
		}
		std::sort(ranked.begin(), ranked.end(),
			[](const auto& a, const auto& b) { return a.first > b.first; });

		const cv::Rect fullBounds(0, 0, bgrImage.cols, bgrImage.rows);
		const double invScale = 1.0 / workScale;
		const double workImgArea = static_cast<double>(workBgr.cols * workBgr.rows);
		const double minWorkArea = std::max(
			static_cast<double>(kMinRoiSize * kMinRoiSize) * workScale * workScale * 0.75,
			workImgArea * 0.015);

		cv::Rect bestRect;
		double bestRankMetric = -1.0;
		double bestRawScore = -1.0;
		const size_t maxCandidates = std::min<size_t>(ranked.size(), 5);

		for (size_t c = 0; c < maxCandidates; ++c) {
			const int area = ranked[c].first;
			if (static_cast<double>(area) < minWorkArea) {
				break;
			}
			const int lbl = ranked[c].second;

			// Extract pure-shirt interior ROI via Distance Transform (avoids background walls & arms on T-shaped shirts)
			cv::Mat compMask = (labels == lbl);
			double maxRadius = 0.0;
			cv::Point maxLoc;
			findDeepestMaskPoint(compMask, maxLoc, maxRadius);

			// Reject very skinny strips (e.g. chair rims or hanging edges)
			if (maxRadius < 8.0) {
				continue;
			}

			cv::Rect workInner = extractInteriorMaskRect(compMask, maxLoc, maxRadius, 0.94);

			// Apply a tiny inward margin (~4% / min 2px) so blur/dilation halo never bleeds background into the ROI
			const int trimX = std::max(2, static_cast<int>(std::lround(workInner.width * 0.04)));
			const int trimY = std::max(2, static_cast<int>(std::lround(workInner.height * 0.04)));
			if (workInner.width - 2 * trimX >= 8 && workInner.height - 2 * trimY >= 8) {
				workInner.x += trimX;
				workInner.y += trimY;
				workInner.width -= 2 * trimX;
				workInner.height -= 2 * trimY;
			}

			cv::Rect origBox(
				static_cast<int>(std::floor(workInner.x * invScale)),
				static_cast<int>(std::floor(workInner.y * invScale)),
				static_cast<int>(std::ceil(workInner.width * invScale)),
				static_cast<int>(std::ceil(workInner.height * invScale)));
			origBox &= fullBounds;

			if (origBox.width < kMinRoiSize || origBox.height < kMinRoiSize) {
				continue;
			}

			// Ignore tiny objects stuck exclusively in the bottom-most 20% strip (e.g., chair backs / desks)
			if (origBox.y > static_cast<int>(bgrImage.rows * 0.80)) {
				continue;
			}

			const double score = compareUniformHist(refHist, calcHsvHist(bgrImage(origBox)));

			// Favor larger, more central regions when scores are close (avoids small corner background objects)
			const double areaFrac = std::clamp(static_cast<double>(area) / workImgArea, 0.0, 0.35);
			const double cx = (origBox.x + origBox.width * 0.5) / static_cast<double>(bgrImage.cols);
			const double cy = (origBox.y + origBox.height * 0.5) / static_cast<double>(bgrImage.rows);
			const double centerDist = std::hypot(cx - 0.5, cy - 0.55);
			const double centerBonus = std::clamp(1.0 - centerDist * 0.45, 0.65, 1.0);
			const double rankMetric = score * (0.70 + areaFrac) * centerBonus;

			if (score >= 0.45 && rankMetric > bestRankMetric) {
				bestRankMetric = rankMetric;
				bestRawScore = score;
				bestRect = origBox;
			}
		}

		if (bestRawScore >= 0.45 && bestRect.width >= kMinRoiSize && bestRect.height >= kMinRoiSize) {
			if (outFoundMatch != nullptr) {
				*outFoundMatch = true;
			}
			return bestRect;
		}

		return fallback;
	}

	double compareUniformHist(const cv::Mat& refHist, const cv::Mat& targetHist) {
		if (refHist.empty() || targetHist.empty()) {
			return 0.0;
		}
		if (refHist.rows != targetHist.rows || refHist.cols != targetHist.cols || refHist.type() != targetHist.type()) {
			return 0.0;
		}

		// 1. Primary 2D H-S Bhattacharyya similarity (with gentle circular-H / linear-S smoothing)
		const cv::Mat sRef = smoothHsvHist(refHist, 1.6, 3.2);
		const cv::Mat sTarget = smoothHsvHist(targetHist, 1.6, 3.2);

		const double dist2D = cv::compareHist(sRef, sTarget, cv::HISTCMP_BHATTACHARYYA);
		if (std::isnan(dist2D) || std::isinf(dist2D)) {
			return 0.0;
		}
		const double score2D = std::clamp(1.0 - dist2D, 0.0, 1.0);

		// 2. Chromatic lighting invariance: when BOTH reference and target are clearly colored
		//    (chromatic fraction >= 55%, excluding white/gray/achromatic fabrics), dimming room light
		//    raises S while preserving Hue. Blend 1D chromatic Hue similarity to prevent false rejects in dim light.
		const double refChrom = calcChromaticFraction(refHist);
		const double tgtChrom = calcChromaticFraction(targetHist);
		if (refChrom >= 0.55 && tgtChrom >= 0.55) {
			const double refMeanS = calcMeanSatFromHist(refHist);
			const double tgtMeanS = calcMeanSatFromHist(targetHist);
			// Apply dim-light hue assist only when target saturation is comparable or deeper (not washed-out pastel)
			if (tgtMeanS >= refMeanS * 0.65) {
				const cv::Mat hRef = calcSmoothedChromaticHue(refHist, 2.2);
				const cv::Mat hTgt = calcSmoothedChromaticHue(targetHist, 2.2);
				const double distH = cv::compareHist(hRef, hTgt, cv::HISTCMP_BHATTACHARYYA);
				if (!std::isnan(distH) && !std::isinf(distH)) {
					const double scoreH = std::clamp(1.0 - distH, 0.0, 1.0);
					const double blended = 0.25 * score2D + 0.75 * scoreH;
					return std::clamp(std::max(score2D, blended), 0.0, 1.0);
				}
			}
		}

		return score2D;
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
			cv::FileStorage fs(".yml", cv::FileStorage::WRITE | cv::FileStorage::MEMORY);
			fs << "refHist" << refHist;
			fs << "threshold" << std::clamp(threshold, 0.0, 1.0);
			fs << "meanBgr" << meanBgr;
			return writeAll(filePath, fs.releaseAndGetString());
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
			std::string text;
			if (!readAll(filePath, text) || text.empty()) {
				return false;
			}
			cv::FileStorage fs(text, cv::FileStorage::READ | cv::FileStorage::MEMORY);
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
