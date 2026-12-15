#include "AppState.h"
#include <opencv2/core/version.hpp>

// Automatically link the matching OpenCV world library for both OpenCV 4.8+ and 5.1.0+
#define UAG_CV_VER_STR CVAUX_STR(CV_VERSION_MAJOR) CVAUX_STR(CV_VERSION_MINOR) CVAUX_STR(CV_VERSION_REVISION)
#ifdef _DEBUG
#pragma comment(lib, "opencv_world" UAG_CV_VER_STR "d.lib")
#else
#pragma comment(lib, "opencv_world" UAG_CV_VER_STR ".lib")
#endif

AppState& AppState::get() {
	static AppState instance;
	return instance;
}
