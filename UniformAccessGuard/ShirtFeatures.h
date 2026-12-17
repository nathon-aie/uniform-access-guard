#pragma once

// Distinctive shirt features on top of the colour histogram:
//   - Logo / emblem / printed text: ORB keypoints + ratio test + RANSAC homography (scale, rotation and light tolerant)
//   - Fabric pattern (plain / stripes / check): 2x2-cell uniform-LBP texture histogram (Bhattacharyya similarity)
// The reference is built from the ROI chosen in Form 2 and saved next to uniform_ref.yml as uniform_features.yml.

#ifdef __cplusplus_cli
#pragma managed(push, off)
#endif

#include <opencv2/core.hpp>
#include <string>
#include <vector>

namespace ShirtFeatures {

	constexpr int    kNormWidth = 240;          // crops are resized to this width before ORB / LBP
	constexpr int    kMinRefKeypoints = 30;     // fewer => plain shirt, logo check is skipped automatically
	constexpr int    kMinInliers = 15;          // homography inliers needed to call the logo "found"
	constexpr double kMinInlierRatio = 0.45;    // inliers / ratio-test matches (rejects random geometry)
	constexpr int    kMinCropWidth = 48;        // torso narrower than this (person far away): logo cannot be verified

	// Lighting-tolerant shirt colour. Lab colour space: the hue ANGLE of coloured pixels (a*, b*) barely changes
	// when the light gets brighter / dimmer or comes from another side, unlike HSV hue+saturation which is pure
	// noise on black / white / grey fabric. Brightness (median L*) is compared with a wide log tolerance, so only
	// large jumps (black vs white vs grey) count.
	constexpr int    kColourHueBins = 16;
	// A pixel counts as "coloured" when its chroma |a*,b*| >= kChromaMin AND >= kChromaRel * (L + kChromaOffset):
	// relative chroma, so a white shirt under warm light (C ~ 18 at L 235) or dark-fabric sensor noise stays grey,
	// while navy in dim light (C ~ 21 at L 19) stays coloured. Grey-ish <= 0.07, coloured >= 0.35 in tests.
	constexpr int    kChromaMin = 8;
	constexpr double kChromaRel = 0.15;
	constexpr int    kChromaOffset = 50;
	constexpr double kLightSigma = 0.6;        // log-brightness tolerance (x1.8 brighter still scores ~0.7)
	struct Colour {
		cv::Mat hueHist;                        // 1 x kColourHueBins, CV_32F, L1-normalised (coloured pixels only)
		double chromaFrac = 0.0;                // share of coloured pixels
		double medianL = -1.0;                  // 0..255 (OpenCV 8-bit L*), -1 = not set
		bool valid() const { return medianL >= 0.0 && hueHist.rows == 1 && hueHist.cols == kColourHueBins; }
	};
	Colour colourSignature(const cv::Mat& bgr, const cv::Mat& mask = cv::Mat()); // mask: CV_8U, same size, 0 = ignore
	double colourSimilarity(const Colour& ref, const Colour& target);           // 0..1, same threshold as Form 2
	// Signature from a single mean colour (uniform_ref.yml "meanBgr"): lets references saved before the colour
	// signature existed use the lighting-tolerant score without saving the shirt again in Form 2.
	inline Colour colourFromMeanBgr(const cv::Scalar& bgr) { return colourSignature(cv::Mat(8, 8, CV_8UC3, bgr)); }

	struct Reference {
		Colour colour;                          // empty in files saved by older builds
		std::vector<cv::KeyPoint> keypoints;
		cv::Mat descriptors;                    // ORB, CV_8U
		cv::Mat lbpHist;                        // 4 x 59 bins, L1-normalised, CV_32F
		cv::Size normSize;                      // size of the normalised reference image
		bool valid() const { return !lbpHist.empty(); }
		bool hasLogo() const { return static_cast<int>(keypoints.size()) >= kMinRefKeypoints && !descriptors.empty(); }
	};

	struct Settings {
		bool requireLogo = true;                // only applied when the reference actually has a logo / text
		bool requirePattern = false;
		double patternThreshold = 0.57;     // midway between same-pattern (>= 0.62) and different-pattern (<= 0.51) in tests
	};

	struct Match {
		bool logoChecked = false;               // false when the reference is plain or the person is too small
		bool logoFound = false;
		int inliers = 0;
		int goodMatches = 0;
		double patternScore = 0.0;
		double colourScore = -1.0;              // colourSimilarity(), -1 when the reference has no colour signature
		std::vector<cv::Point> logoQuad;        // reference outline projected into the crop (crop pixel coords)
	};

	bool buildReference(const cv::Mat& bgrRoi, Reference& out);
	Match compare(const Reference& ref, const cv::Mat& bgrCrop);

	// Keypoints of `bgrRoi` in ROI pixel coordinates, for drawing what the reference "sees" in Form 2.
	std::vector<cv::Point2f> detectKeypointsForPreview(const cv::Mat& bgrRoi);

	// Process-wide reference + settings shared by Form 1 and Form 2 (UI thread only).
	Reference& shared();
	Settings& settings();

	bool save(const std::string& filePathUtf8, const Reference& ref, const Settings& s);
	bool load(const std::string& filePathUtf8, Reference& ref, Settings& s);

} // namespace ShirtFeatures

#ifdef __cplusplus_cli
#pragma managed(pop)
#endif
