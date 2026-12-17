#pragma once

#ifdef __cplusplus_cli

#pragma managed(push, off)
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/imgcodecs.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>
#pragma managed(pop)

namespace ImageUtils {

	// Converts a System::String^ to a UTF-8 std::string safely.
	inline std::string ManagedToUtf8(System::String^ str) {
		if (System::String::IsNullOrEmpty(str)) {
			return std::string();
		}
		array<System::Byte>^ bytes = System::Text::Encoding::UTF8->GetBytes(str);
		if (bytes->Length == 0) {
			return std::string();
		}
		std::string result(static_cast<size_t>(bytes->Length), '\0');
		pin_ptr<System::Byte> pinned = &bytes[0];
		std::memcpy(&result[0], pinned, static_cast<size_t>(bytes->Length));
		return result;
	}

	// Converts a UTF-8 std::string to a System::String^ safely (preserves Thai & Unicode).
	inline System::String^ Utf8ToManaged(const std::string& utf8) {
		if (utf8.empty()) {
			return System::String::Empty;
		}
		array<System::Byte>^ bytes = gcnew array<System::Byte>(static_cast<int>(utf8.size()));
		pin_ptr<System::Byte> pinned = &bytes[0];
		std::memcpy(pinned, utf8.data(), utf8.size());
		return System::Text::Encoding::UTF8->GetString(bytes);
	}

	// Loads an image from any Unicode/Thai path on Windows using .NET File IO + cv::imdecode.
	inline cv::Mat LoadImageUnicode(System::String^ filePath) {
		if (System::String::IsNullOrEmpty(filePath) || !System::IO::File::Exists(filePath)) {
			return cv::Mat();
		}
		array<System::Byte>^ bytes = System::IO::File::ReadAllBytes(filePath);
		if (bytes == nullptr || bytes->Length == 0) {
			return cv::Mat();
		}
		std::vector<uchar> buffer(static_cast<size_t>(bytes->Length));
		pin_ptr<System::Byte> pinned = &bytes[0];
		std::memcpy(buffer.data(), pinned, buffer.size());
		return cv::imdecode(buffer, cv::IMREAD_COLOR);
	}

	// Maps a PictureBox mouse coordinate (SizeMode = Zoom, with letterbox padding) to image coordinates.
	inline cv::Point toImagePoint(System::Drawing::Point mousePt, System::Drawing::Size boxSize, cv::Size imgSize) {
		if (boxSize.Width <= 0 || boxSize.Height <= 0 || imgSize.width <= 0 || imgSize.height <= 0) {
			return cv::Point(0, 0);
		}
		double scaleX = static_cast<double>(boxSize.Width) / static_cast<double>(imgSize.width);
		double scaleY = static_cast<double>(boxSize.Height) / static_cast<double>(imgSize.height);
		double scale = std::min(scaleX, scaleY);
		if (scale <= 0.0) {
			return cv::Point(0, 0);
		}

		double dispW = imgSize.width * scale;
		double dispH = imgSize.height * scale;
		double offsetX = (boxSize.Width - dispW) * 0.5;
		double offsetY = (boxSize.Height - dispH) * 0.5;

		int ix = static_cast<int>(std::lround((mousePt.X - offsetX) / scale));
		int iy = static_cast<int>(std::lround((mousePt.Y - offsetY) / scale));

		ix = std::clamp(ix, 0, imgSize.width);
		iy = std::clamp(iy, 0, imgSize.height);
		return cv::Point(ix, iy);
	}

	// Maps an image-space rectangle back to PictureBox client coordinates (SizeMode = Zoom).
	inline System::Drawing::Rectangle toControlRect(const cv::Rect& imgRect, System::Drawing::Size boxSize, cv::Size imgSize) {
		if (boxSize.Width <= 0 || boxSize.Height <= 0 || imgSize.width <= 0 || imgSize.height <= 0) {
			return System::Drawing::Rectangle(0, 0, 0, 0);
		}
		double scaleX = static_cast<double>(boxSize.Width) / static_cast<double>(imgSize.width);
		double scaleY = static_cast<double>(boxSize.Height) / static_cast<double>(imgSize.height);
		double scale = std::min(scaleX, scaleY);

		double dispW = imgSize.width * scale;
		double dispH = imgSize.height * scale;
		double offsetX = (boxSize.Width - dispW) * 0.5;
		double offsetY = (boxSize.Height - dispH) * 0.5;

		int x1 = static_cast<int>(std::lround(offsetX + imgRect.x * scale));
		int y1 = static_cast<int>(std::lround(offsetY + imgRect.y * scale));
		int x2 = static_cast<int>(std::lround(offsetX + (imgRect.x + imgRect.width) * scale));
		int y2 = static_cast<int>(std::lround(offsetY + (imgRect.y + imgRect.height) * scale));

		return System::Drawing::Rectangle(x1, y1, std::max(0, x2 - x1), std::max(0, y2 - y1));
	}

} // namespace ImageUtils

// Converts cv::Mat to System::Drawing::Bitmap^ safely (stride-aware for arbitrary widths).
inline System::Drawing::Bitmap^ MatToBitmap(const cv::Mat& m) {
	if (m.empty()) {
		return nullptr;
	}

	cv::Mat bgr;
	if (m.type() == CV_8UC3) {
		bgr = m;
	}
	else if (m.type() == CV_8UC1) {
		cv::cvtColor(m, bgr, cv::COLOR_GRAY2BGR);
	}
	else if (m.type() == CV_8UC4) {
		cv::cvtColor(m, bgr, cv::COLOR_BGRA2BGR);
	}
	else {
		cv::Mat converted;
		m.convertTo(converted, CV_8U);
		if (converted.channels() == 1) {
			cv::cvtColor(converted, bgr, cv::COLOR_GRAY2BGR);
		}
		else if (converted.channels() == 4) {
			cv::cvtColor(converted, bgr, cv::COLOR_BGRA2BGR);
		}
		else {
			bgr = converted;
		}
	}

	System::Drawing::Bitmap^ bmp = gcnew System::Drawing::Bitmap(
		bgr.cols,
		bgr.rows,
		System::Drawing::Imaging::PixelFormat::Format24bppRgb
	);

	System::Drawing::Rectangle lockRect(0, 0, bgr.cols, bgr.rows);
	System::Drawing::Imaging::BitmapData^ bmpData = bmp->LockBits(
		lockRect,
		System::Drawing::Imaging::ImageLockMode::WriteOnly,
		System::Drawing::Imaging::PixelFormat::Format24bppRgb
	);

	try {
		const size_t rowBytes = static_cast<size_t>(bgr.cols) * 3;
		unsigned char* dstBase = static_cast<unsigned char*>(bmpData->Scan0.ToPointer());
		const int dstStride = bmpData->Stride;
		for (int y = 0; y < bgr.rows; ++y) {
			const unsigned char* srcRow = bgr.ptr<unsigned char>(y);
			std::memcpy(dstBase + static_cast<size_t>(y) * static_cast<size_t>(dstStride), srcRow, rowBytes);
		}
	}
	finally {
		bmp->UnlockBits(bmpData);
	}

	return bmp;
}

#endif
