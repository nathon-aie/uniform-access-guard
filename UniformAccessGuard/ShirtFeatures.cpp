#include "ShirtFeatures.h"

#include <opencv2/calib3d.hpp>
#include <opencv2/features2d.hpp>
#include <opencv2/imgproc.hpp>

#ifndef NOMINMAX
#define NOMINMAX // keep std::min / std::max usable
#endif
#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace ShirtFeatures {

	namespace {
		// Uniform LBP: the 58 patterns with <= 2 bit transitions get their own bin, everything else bin 58.
		const std::array<unsigned char, 256>& uniformLut() {
			static const std::array<unsigned char, 256> lut = [] {
				std::array<unsigned char, 256> t{};
				unsigned char next = 0;
				for (int v = 0; v < 256; ++v) {
					int transitions = 0;
					for (int i = 0; i < 8; ++i) transitions += ((v >> i) & 1) != ((v >> ((i + 1) % 8)) & 1);
					t[v] = (transitions <= 2) ? next++ : 58;
				}
				return t;
			}();
			return lut;
		}

		cv::Ptr<cv::ORB> makeOrb() {
			// fastThreshold 25 + pre-blur keeps fabric noise out (a plain shirt yields ~0 keypoints).
			return cv::ORB::create(800, 1.2f, 8, 15, 0, 2, cv::ORB::HARRIS_SCORE, 15, 25);
		}

		// Grey, fixed width, light blur + CLAHE so lighting changes between reference and camera matter less.
		cv::Mat normalise(const cv::Mat& bgr) {
			cv::Mat gray;
			if (bgr.channels() == 3) cv::cvtColor(bgr, gray, cv::COLOR_BGR2GRAY);
			else gray = bgr.clone();
			const double s = static_cast<double>(kNormWidth) / std::max(1, gray.cols);
			cv::resize(gray, gray, cv::Size(kNormWidth, std::max(8, cvRound(gray.rows * s))), 0, 0,
				s < 1.0 ? cv::INTER_AREA : cv::INTER_LINEAR);
			cv::GaussianBlur(gray, gray, cv::Size(3, 3), 0);
			cv::createCLAHE(2.0, cv::Size(4, 4))->apply(gray, gray);
			return gray;
		}

		cv::Mat lbpHistogram(const cv::Mat& gray) {
			cv::Mat g;
			cv::resize(gray, g, cv::Size(128, 128), 0, 0, cv::INTER_AREA);
			const auto& lut = uniformLut();
			cv::Mat hist = cv::Mat::zeros(4, 59, CV_32F); // 2x2 cells keep the layout (stripe direction)
			for (int y = 1; y < 127; ++y) {
				for (int x = 1; x < 127; ++x) {
					const unsigned char c = g.at<unsigned char>(y, x);
					const int code =
						(g.at<unsigned char>(y - 1, x - 1) >= c) << 0 | (g.at<unsigned char>(y - 1, x) >= c) << 1 |
						(g.at<unsigned char>(y - 1, x + 1) >= c) << 2 | (g.at<unsigned char>(y, x + 1) >= c) << 3 |
						(g.at<unsigned char>(y + 1, x + 1) >= c) << 4 | (g.at<unsigned char>(y + 1, x) >= c) << 5 |
						(g.at<unsigned char>(y + 1, x - 1) >= c) << 6 | (g.at<unsigned char>(y, x - 1) >= c) << 7;
					const int cell = (y >= 64 ? 2 : 0) + (x >= 64 ? 1 : 0);
					hist.at<float>(cell, lut[code]) += 1.0f;
				}
			}
			cv::normalize(hist, hist, 1.0, 0.0, cv::NORM_L1);
			return hist.reshape(1, 1);
		}

		bool sane(const cv::Mat& H, const cv::Size& refSize, const cv::Size& cropSize, std::vector<cv::Point>& quadOut) {
			if (H.empty() || std::abs(cv::determinant(H(cv::Rect(0, 0, 2, 2)))) < 1e-3) return false;
			std::vector<cv::Point2f> corners = { {0.f, 0.f}, {static_cast<float>(refSize.width), 0.f},
				{static_cast<float>(refSize.width), static_cast<float>(refSize.height)}, {0.f, static_cast<float>(refSize.height)} };
			std::vector<cv::Point2f> projected;
			cv::perspectiveTransform(corners, projected, H);
			quadOut.clear();
			for (const auto& p : projected) quadOut.push_back(cv::Point(cvRound(p.x), cvRound(p.y)));
			// A real match maps the reference to a convex shape of plausible size (not folded or collapsed).
			const double area = std::abs(cv::contourArea(projected));
			const double cropArea = static_cast<double>(cropSize.area());
			return cv::isContourConvex(quadOut) && area > cropArea * 0.02 && area < cropArea * 25.0;
		}
	}

	Colour colourSignature(const cv::Mat& bgr, const cv::Mat& mask) {
		Colour c;
		if (bgr.empty() || bgr.type() != CV_8UC3) return c;
		cv::Mat img = bgr, msk = (mask.size() == bgr.size() && mask.type() == CV_8U) ? mask : cv::Mat();
		if (img.cols > 160) { // plenty of pixels for a colour statistic, keeps it ~0.2 ms
			const cv::Size workSize(160, std::max(1, img.rows * 160 / img.cols)); // ("small" is a Windows macro)
			cv::resize(img, img, workSize, 0, 0, cv::INTER_AREA);
			if (!msk.empty()) cv::resize(msk, msk, workSize, 0, 0, cv::INTER_NEAREST);
		}
		cv::Mat lab;
		cv::cvtColor(img, lab, cv::COLOR_BGR2Lab);
		std::array<int, 256> lHist{};
		std::array<double, kColourHueBins> hue{};
		int count = 0, chroma = 0;
		for (int y = 0; y < lab.rows; ++y) {
			const cv::Vec3b* row = lab.ptr<cv::Vec3b>(y);
			const uchar* mrow = msk.empty() ? nullptr : msk.ptr<uchar>(y);
			for (int x = 0; x < lab.cols; ++x) {
				if (mrow != nullptr && mrow[x] == 0) continue;
				const int L = row[x][0], a = row[x][1] - 128, b = row[x][2] - 128;
				++lHist[L];
				++count;
				const double C = std::sqrt(static_cast<double>(a * a + b * b));
				if (C < kChromaMin || C < kChromaRel * (L + kChromaOffset)) continue; // grey-ish pixel
				++chroma;
				const double ang = std::atan2(static_cast<double>(b), static_cast<double>(a)); // -pi..pi
				const int bin = std::min(kColourHueBins - 1, static_cast<int>((ang + CV_PI) / (2.0 * CV_PI) * kColourHueBins));
				hue[bin] += std::min(C, 60.0);
			}
		}
		if (count < 30) return c; // too few body pixels to judge
		int acc = 0, median = 0;
		while (median < 255 && (acc += lHist[median]) < (count + 1) / 2) ++median;
		c.medianL = median;
		c.chromaFrac = static_cast<double>(chroma) / count;
		c.hueHist = cv::Mat::zeros(1, kColourHueBins, CV_32F);
		double total = 0.0;
		for (int i = 0; i < kColourHueBins; ++i) { // circular [1 2 1] smoothing: neighbouring hues stay similar
			const double v = hue[(i + kColourHueBins - 1) % kColourHueBins] + 2.0 * hue[i] + hue[(i + 1) % kColourHueBins];
			c.hueHist.at<float>(0, i) = static_cast<float>(v);
			total += v;
		}
		if (total > 0.0) c.hueHist /= total;
		return c;
	}

	double colourSimilarity(const Colour& ref, const Colour& t) {
		if (!ref.valid() || !t.valid()) return 0.0;
		const double lr = std::log((t.medianL + 20.0) / (ref.medianL + 20.0));
		const double light = std::exp(-(lr * lr) / (2.0 * kLightSigma * kLightSigma));
		const double fracSim = std::clamp(1.0 - std::abs(t.chromaFrac - ref.chromaFrac), 0.0, 1.0);
		if (ref.chromaFrac >= 0.35) {
			// Coloured shirt: the hue angle decides, brightness / colourfulness only nudge.
			double hueSim = 0.0;
			if (t.chromaFrac >= 0.10) {
				for (int i = 0; i < kColourHueBins; ++i) hueSim += std::sqrt(static_cast<double>(ref.hueHist.at<float>(0, i)) * t.hueHist.at<float>(0, i));
			}
			return std::clamp(hueSim * std::sqrt(fracSim) * std::sqrt(light), 0.0, 1.0);
		}
		// Black / white / grey shirt: must stay grey-ish, and roughly as dark / bright as the reference.
		return std::clamp(std::sqrt(light) * std::pow(fracSim, 1.5), 0.0, 1.0);
	}

	bool buildReference(const cv::Mat& bgrRoi, Reference& out) {
		out = Reference();
		if (bgrRoi.empty()) return false;
		const cv::Mat gray = normalise(bgrRoi);
		makeOrb()->detectAndCompute(gray, cv::noArray(), out.keypoints, out.descriptors);
		out.lbpHist = lbpHistogram(gray);
		out.normSize = gray.size();
		out.colour = colourSignature(bgrRoi);
		return true;
	}

	Match compare(const Reference& ref, const cv::Mat& bgrCrop) {
		Match m;
		if (!ref.valid() || bgrCrop.empty()) return m;
		if (ref.colour.valid()) m.colourScore = colourSimilarity(ref.colour, colourSignature(bgrCrop));
		const cv::Mat gray = normalise(bgrCrop);
		m.patternScore = std::clamp(1.0 - cv::compareHist(ref.lbpHist, lbpHistogram(gray), cv::HISTCMP_BHATTACHARYYA), 0.0, 1.0);

		if (!ref.hasLogo() || bgrCrop.cols < kMinCropWidth) return m;
		m.logoChecked = true;

		std::vector<cv::KeyPoint> kps;
		cv::Mat desc;
		makeOrb()->detectAndCompute(gray, cv::noArray(), kps, desc);
		if (desc.empty() || kps.size() < 8) return m;

		std::vector<std::vector<cv::DMatch>> knn;
		cv::BFMatcher(cv::NORM_HAMMING).knnMatch(ref.descriptors, desc, knn, 2);
		std::vector<cv::Point2f> src, dst;
		for (const auto& pair : knn) {
			if (pair.size() == 2 && pair[0].distance < 0.8f * pair[1].distance) {
				src.push_back(ref.keypoints[pair[0].queryIdx].pt);
				dst.push_back(kps[pair[0].trainIdx].pt);
			}
		}
		m.goodMatches = static_cast<int>(src.size());
		if (m.goodMatches < 8) return m;

		cv::Mat mask;
		const cv::Mat H = cv::findHomography(src, dst, cv::RANSAC, 5.0, mask);
		if (H.empty()) return m;
		m.inliers = cv::countNonZero(mask);
		std::vector<cv::Point> quad;
		const bool geometryOk = sane(H, ref.normSize, gray.size(), quad);
		m.logoFound = geometryOk && m.inliers >= kMinInliers &&
			static_cast<double>(m.inliers) / m.goodMatches >= kMinInlierRatio;
		if (m.logoFound) {
			const double back = static_cast<double>(bgrCrop.cols) / kNormWidth; // normalised -> crop pixels
			for (auto& p : quad) p = cv::Point(cvRound(p.x * back), cvRound(p.y * back));
			m.logoQuad = quad;
		}
		return m;
	}

	std::vector<cv::Point2f> detectKeypointsForPreview(const cv::Mat& bgrRoi) {
		std::vector<cv::Point2f> pts;
		if (bgrRoi.empty()) return pts;
		std::vector<cv::KeyPoint> kps;
		makeOrb()->detect(normalise(bgrRoi), kps);
		const float back = static_cast<float>(bgrRoi.cols) / kNormWidth;
		for (const auto& k : kps) pts.push_back(k.pt * back);
		return pts;
	}

	Reference& shared() {
		static Reference ref;
		return ref;
	}

	Settings& settings() {
		static Settings s;
		return s;
	}

	namespace {
		std::wstring widen(const std::string& utf8) {
			const int n = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
			std::wstring w(n > 0 ? n - 1 : 0, L'\0');
			if (n > 1) MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, &w[0], n);
			return w;
		}
	}

	// FileStorage goes through memory + _wfopen so Thai / Unicode install folders work.
	bool save(const std::string& filePathUtf8, const Reference& ref, const Settings& s) {
		if (!ref.valid()) return false;
		try {
			cv::FileStorage fs(".yml", cv::FileStorage::WRITE | cv::FileStorage::MEMORY);
			cv::write(fs, "keypoints", ref.keypoints);
			fs << "descriptors" << ref.descriptors << "lbpHist" << ref.lbpHist << "normSize" << ref.normSize;
			fs << "requireLogo" << static_cast<int>(s.requireLogo) << "requirePattern" << static_cast<int>(s.requirePattern)
				<< "patternThreshold" << s.patternThreshold;
			if (ref.colour.valid()) {
				fs << "colourHue" << ref.colour.hueHist << "colourChroma" << ref.colour.chromaFrac << "colourL" << ref.colour.medianL;
			}
			const std::string text = fs.releaseAndGetString();
			FILE* f = nullptr;
			if (_wfopen_s(&f, widen(filePathUtf8).c_str(), L"wb") != 0 || f == nullptr) return false;
			const bool ok = std::fwrite(text.data(), 1, text.size(), f) == text.size();
			std::fclose(f);
			return ok;
		}
		catch (const cv::Exception&) {
			return false;
		}
	}

	bool load(const std::string& filePathUtf8, Reference& ref, Settings& s) {
		FILE* f = nullptr;
		if (_wfopen_s(&f, widen(filePathUtf8).c_str(), L"rb") != 0 || f == nullptr) return false;
		std::string text;
		char buf[65536];
		for (size_t n; (n = std::fread(buf, 1, sizeof(buf), f)) > 0;) text.append(buf, n);
		std::fclose(f);
		try {
			cv::FileStorage fs(text, cv::FileStorage::READ | cv::FileStorage::MEMORY);
			Reference r;
			cv::read(fs["keypoints"], r.keypoints);
			fs["descriptors"] >> r.descriptors;
			fs["lbpHist"] >> r.lbpHist;
			fs["normSize"] >> r.normSize;
			if (r.lbpHist.empty() || r.lbpHist.cols != 4 * 59 || r.lbpHist.rows != 1 || r.lbpHist.type() != CV_32F ||
				r.descriptors.rows != static_cast<int>(r.keypoints.size()) ||
				(!r.descriptors.empty() && (r.descriptors.type() != CV_8U || r.descriptors.cols != 32))) return false; // ORB = 32-byte binary rows
			if (!fs["colourHue"].empty()) {
				fs["colourHue"] >> r.colour.hueHist;
				fs["colourChroma"] >> r.colour.chromaFrac;
				fs["colourL"] >> r.colour.medianL;
				if (!r.colour.valid() || r.colour.hueHist.type() != CV_32F) r.colour = Colour(); // damaged: ignore colour only
			}
			Settings loaded;
			int flag = 1;
			if (!fs["requireLogo"].empty()) { fs["requireLogo"] >> flag; loaded.requireLogo = flag != 0; }
			if (!fs["requirePattern"].empty()) { fs["requirePattern"] >> flag; loaded.requirePattern = flag != 0; }
			if (!fs["patternThreshold"].empty()) fs["patternThreshold"] >> loaded.patternThreshold;
			loaded.patternThreshold = std::clamp(loaded.patternThreshold, 0.3, 0.95);
			ref = r;
			s = loaded;
			return true;
		}
		catch (const cv::Exception&) {
			return false;
		}
	}

} // namespace ShirtFeatures
