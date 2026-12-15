#pragma once

#ifdef __cplusplus_cli
#pragma managed(push, off)
#endif

#include <opencv2/core.hpp>
#include <string>

namespace UniformAnalysis {

	constexpr int kHueBins = 30;
	constexpr int kSatBins = 32;
	constexpr int kMinRoiSize = 20;

	// Computes normalized 2D H-S histogram (30x32, CV_32FC1) from a BGR ROI image.
	cv::Mat calcHsvHist(const cv::Mat& bgrRoi);

	// Computes clamped torso bounding box (width 25%-75%, height 20%-50%) within frame bounds.
	cv::Rect computeTorsoRect(const cv::Size& frameSize, const cv::Rect& person);

	// Computes default center test ROI (width 25%-75%, height 25%-65%) for quick single-image test.
	cv::Rect computeDefaultTestRect(const cv::Size& imageSize);

	// Automatically locates the shirt region matching refHist in a test image via
	// H-S Histogram Backprojection + morphological contour filtering.
	// Falls back to computeDefaultTestRect if no matching shirt region is found.
	cv::Rect findBestUniformRoi(const cv::Mat& bgrImage,
		const cv::Mat& refHist,
		bool* outFoundMatch = nullptr);

	// Computes similarity score in [0..1] using 1 - Bhattacharyya distance between two H-S histograms.
	double compareUniformHist(const cv::Mat& refHist, const cv::Mat& targetHist);

	// Computes mean BGR color of an ROI.
	cv::Scalar calcMeanBgr(const cv::Mat& bgrRoi);

	// Computes mean HSV color (OpenCV scale: H 0..179, S 0..255, V 0..255) of an ROI.
	cv::Scalar calcMeanHsv(const cv::Mat& bgrRoi);

	// Computes mean Saturation [0..255] directly from a normalized 30x32 H-S histogram.
	double calcMeanSatFromHist(const cv::Mat& hist);

	// Estimates representative BGR color from a normalized 30x32 H-S histogram (fallback when reopening form).
	cv::Scalar estimateMeanBgrFromHist(const cv::Mat& hist);

	// Renders a composite visualization combining:
	//   1) Hue bar chart (30 bins colored by real HSV hue)
	//   2) Saturation distribution + mean S summary bar
	//   3) 2D H-S heatmap (X = Hue, Y = Saturation)
	cv::Mat renderCompositeHistPreview(const cv::Mat& hist, int width, int height);

	// Saves reference histogram, threshold, and mean BGR color to an OpenCV YAML file.
	bool saveUniformReference(const std::string& filePath,
		const cv::Mat& refHist,
		double threshold,
		const cv::Scalar& meanBgr);

	// Loads reference histogram, threshold, and mean BGR color from an OpenCV YAML file.
	bool loadUniformReference(const std::string& filePath,
		cv::Mat& outRefHist,
		double& outThreshold,
		cv::Scalar& outMeanBgr);

} // namespace UniformAnalysis

#ifdef __cplusplus_cli
#pragma managed(pop)
#endif
