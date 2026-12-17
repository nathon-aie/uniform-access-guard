#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <wincrypt.h>
#include <objbase.h>
#include <dshow.h>
#include <mfapi.h>
#include <mfidl.h>
#include <cfgmgr32.h>
#include <initguid.h> // instantiate DEVPKEY_* GUIDs in this translation unit
#include <devpkey.h>

#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "strmiids.lib")
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mf.lib")
#pragma comment(lib, "cfgmgr32.lib")

#include "CameraManager.h"

#include <opencv2/videoio.hpp>
#include <algorithm>
#include <chrono>
#include <cctype>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <sstream>
#include <thread>
#include <unordered_map>

namespace CameraManager {

	namespace {

		std::mutex g_settingsMutex;
		bool g_settingsLoaded = false;
		CameraSettings g_sharedSettings;

		// Serializes process-wide OPENCV_FFMPEG_CAPTURE_OPTIONS env var during cap.open().
		std::mutex g_ffmpegEnvMutex;

		bool isCanceled(const std::atomic<bool>* flag) {
			return flag != nullptr && flag->load(std::memory_order_acquire);
		}

		std::string wideToUtf8(const wchar_t* wstr) {
			if (wstr == nullptr || wstr[0] == L'\0') return std::string();
			const int needed = ::WideCharToMultiByte(CP_UTF8, 0, wstr, -1, nullptr, 0, nullptr, nullptr);
			if (needed <= 1) return std::string();
			std::string out(static_cast<size_t>(needed - 1), '\0');
			::WideCharToMultiByte(CP_UTF8, 0, wstr, -1, &out[0], needed, nullptr, nullptr);
			return out;
		}

		std::wstring utf8ToWide(const std::string& utf8) {
			if (utf8.empty()) return std::wstring();
			const int needed = ::MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
			if (needed <= 0) return std::wstring();
			std::wstring out(static_cast<size_t>(needed), L'\0');
			::MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), &out[0], needed);
			return out;
		}

		std::string trimCopy(const std::string& s) {
			size_t b = 0;
			while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
			size_t e = s.size();
			while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
			return s.substr(b, e - b);
		}

		std::string toLowerAscii(std::string s) {
			for (char& c : s) {
				if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
			}
			return s;
		}

		// Extracts the hardware instance stem (before #{guid}) for matching MSMF symbolic link <-> DirectShow DevicePath.
		std::string canonicalDeviceKey(const std::string& rawPath) {
			std::string low = toLowerAscii(rawPath);
			const size_t brace = low.find("#{");
			if (brace != std::string::npos) {
				low = low.substr(0, brace);
			}
			return low;
		}

		std::string percentEncodeUserInfo(const std::string& value) {
			static const char kHex[] = "0123456789ABCDEF";
			std::string out;
			out.reserve(value.size() * 2);
			for (unsigned char ch : value) {
				const bool unreserved =
					(ch >= 'A' && ch <= 'Z') ||
					(ch >= 'a' && ch <= 'z') ||
					(ch >= '0' && ch <= '9') ||
					ch == '-' || ch == '.' || ch == '_' || ch == '~';
				if (unreserved) {
					out.push_back(static_cast<char>(ch));
				}
				else {
					out.push_back('%');
					out.push_back(kHex[(ch >> 4) & 0x0F]);
					out.push_back(kHex[ch & 0x0F]);
				}
			}
			return out;
		}

		std::string base64Encode(const unsigned char* data, size_t len) {
			static const char kTable[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
			std::string out;
			out.reserve(((len + 2) / 3) * 4);
			for (size_t i = 0; i < len; i += 3) {
				const unsigned int b0 = data[i];
				const unsigned int b1 = (i + 1 < len) ? data[i + 1] : 0;
				const unsigned int b2 = (i + 2 < len) ? data[i + 2] : 0;
				const unsigned int triple = (b0 << 16) | (b1 << 8) | b2;
				out.push_back(kTable[(triple >> 18) & 0x3F]);
				out.push_back(kTable[(triple >> 12) & 0x3F]);
				out.push_back((i + 1 < len) ? kTable[(triple >> 6) & 0x3F] : '=');
				out.push_back((i + 2 < len) ? kTable[triple & 0x3F] : '=');
			}
			return out;
		}

		bool base64Decode(const std::string& input, std::vector<unsigned char>& out) {
			out.clear();
			if (input.empty() || (input.size() % 4) != 0) return false;
			auto val = [](unsigned char c) -> int {
				if (c >= 'A' && c <= 'Z') return c - 'A';
				if (c >= 'a' && c <= 'z') return c - 'a' + 26;
				if (c >= '0' && c <= '9') return c - '0' + 52;
				if (c == '+') return 62;
				if (c == '/') return 63;
				return -1;
			};
			out.reserve((input.size() / 4) * 3);
			for (size_t i = 0; i < input.size(); i += 4) {
				const int v0 = val(static_cast<unsigned char>(input[i]));
				const int v1 = val(static_cast<unsigned char>(input[i + 1]));
				const bool pad2 = (input[i + 2] == '=');
				const bool pad3 = (input[i + 3] == '=');
				const int v2 = pad2 ? 0 : val(static_cast<unsigned char>(input[i + 2]));
				const int v3 = pad3 ? 0 : val(static_cast<unsigned char>(input[i + 3]));
				if (v0 < 0 || v1 < 0 || v2 < 0 || v3 < 0) return false;
				const unsigned int triple =
					(static_cast<unsigned int>(v0) << 18) |
					(static_cast<unsigned int>(v1) << 12) |
					(static_cast<unsigned int>(v2) << 6) |
					static_cast<unsigned int>(v3);
				out.push_back(static_cast<unsigned char>((triple >> 16) & 0xFF));
				if (!pad2) out.push_back(static_cast<unsigned char>((triple >> 8) & 0xFF));
				if (!pad3) out.push_back(static_cast<unsigned char>(triple & 0xFF));
			}
			return true;
		}

		bool readFileUtf8Path(const std::string& utf8Path, std::string& outBytes) {
			outBytes.clear();
			const std::wstring wpath = utf8ToWide(utf8Path);
			if (wpath.empty()) return false;
			HANDLE hFile = ::CreateFileW(wpath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
				OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (hFile == INVALID_HANDLE_VALUE) return false;

			LARGE_INTEGER sz{};
			if (!::GetFileSizeEx(hFile, &sz) || sz.QuadPart <= 0 || sz.QuadPart > 16 * 1024 * 1024) {
				::CloseHandle(hFile);
				return false;
			}
			outBytes.resize(static_cast<size_t>(sz.QuadPart));
			DWORD totalRead = 0;
			while (totalRead < static_cast<DWORD>(sz.QuadPart)) {
				DWORD chunk = 0;
				if (!::ReadFile(hFile, &outBytes[totalRead], static_cast<DWORD>(sz.QuadPart) - totalRead, &chunk, nullptr) || chunk == 0) {
					::CloseHandle(hFile);
					outBytes.clear();
					return false;
				}
				totalRead += chunk;
			}
			::CloseHandle(hFile);
			return true;
		}

		bool writeFileUtf8Path(const std::string& utf8Path, const std::string& bytes) {
			const std::wstring wpath = utf8ToWide(utf8Path);
			if (wpath.empty()) return false;
			HANDLE hFile = ::CreateFileW(wpath.c_str(), GENERIC_WRITE, 0, nullptr,
				CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (hFile == INVALID_HANDLE_VALUE) return false;

			DWORD totalWritten = 0;
			const DWORD total = static_cast<DWORD>(bytes.size());
			while (totalWritten < total) {
				DWORD chunk = 0;
				if (!::WriteFile(hFile, bytes.data() + totalWritten, total - totalWritten, &chunk, nullptr) || chunk == 0) {
					::CloseHandle(hFile);
					return false;
				}
				totalWritten += chunk;
			}
			::CloseHandle(hFile);
			return true;
		}

		struct ScopedComInit {
			bool shouldUninit = false;
			ScopedComInit() {
				const HRESULT hr = ::CoInitializeEx(nullptr, COINIT_MULTITHREADED);
				if (hr == S_OK || hr == S_FALSE) {
					shouldUninit = true;
				}
			}
			~ScopedComInit() {
				if (shouldUninit) {
					::CoUninitialize();
				}
			}
		};

		struct RawEnumDevice {
			std::string name;
			std::string path;
			int index = -1;
		};

		std::vector<RawEnumDevice> enumerateMsmfDevices() {
			std::vector<RawEnumDevice> list;
			const HRESULT hrMf = ::MFStartup(MF_VERSION, MFSTARTUP_LITE);
			if (FAILED(hrMf)) return list;

			IMFAttributes* attrs = nullptr;
			if (SUCCEEDED(::MFCreateAttributes(&attrs, 1)) && attrs != nullptr) {
				if (SUCCEEDED(attrs->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE, MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID))) {
					IMFActivate** devices = nullptr;
					UINT32 count = 0;
					if (SUCCEEDED(::MFEnumDeviceSources(attrs, &devices, &count)) && devices != nullptr) {
						for (UINT32 i = 0; i < count; ++i) {
							RawEnumDevice dev;
							dev.index = static_cast<int>(i);
							wchar_t* nameW = nullptr;
							UINT32 nameLen = 0;
							if (SUCCEEDED(devices[i]->GetAllocatedString(MF_DEVSOURCE_ATTRIBUTE_FRIENDLY_NAME, &nameW, &nameLen)) && nameW != nullptr) {
								dev.name = wideToUtf8(nameW);
								::CoTaskMemFree(nameW);
							}
							wchar_t* linkW = nullptr;
							UINT32 linkLen = 0;
							if (SUCCEEDED(devices[i]->GetAllocatedString(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_SYMBOLIC_LINK, &linkW, &linkLen)) && linkW != nullptr) {
								dev.path = wideToUtf8(linkW);
								::CoTaskMemFree(linkW);
							}
							if (dev.name.empty()) {
								dev.name = "Camera #" + std::to_string(i);
							}
							list.push_back(std::move(dev));
							devices[i]->Release();
						}
						::CoTaskMemFree(devices);
					}
				}
				attrs->Release();
			}

			::MFShutdown();
			return list;
		}

		std::vector<RawEnumDevice> enumerateDshowDevices() {
			std::vector<RawEnumDevice> list;
			ICreateDevEnum* devEnum = nullptr;
			if (FAILED(::CoCreateInstance(CLSID_SystemDeviceEnum, nullptr, CLSCTX_INPROC_SERVER,
				IID_ICreateDevEnum, reinterpret_cast<void**>(&devEnum))) || devEnum == nullptr) {
				return list;
			}

			IEnumMoniker* enumMon = nullptr;
			if (SUCCEEDED(devEnum->CreateClassEnumerator(CLSID_VideoInputDeviceCategory, &enumMon, 0)) && enumMon != nullptr) {
				IMoniker* moniker = nullptr;
				int idx = 0;
				while (enumMon->Next(1, &moniker, nullptr) == S_OK && moniker != nullptr) {
					RawEnumDevice dev;
					dev.index = idx++;
					IPropertyBag* propBag = nullptr;
					if (SUCCEEDED(moniker->BindToStorage(nullptr, nullptr, IID_IPropertyBag, reinterpret_cast<void**>(&propBag))) && propBag != nullptr) {
						VARIANT varName;
						::VariantInit(&varName);
						if (SUCCEEDED(propBag->Read(L"FriendlyName", &varName, nullptr)) && varName.vt == VT_BSTR && varName.bstrVal != nullptr) {
							dev.name = wideToUtf8(varName.bstrVal);
						}
						::VariantClear(&varName);

						VARIANT varPath;
						::VariantInit(&varPath);
						if (SUCCEEDED(propBag->Read(L"DevicePath", &varPath, nullptr)) && varPath.vt == VT_BSTR && varPath.bstrVal != nullptr) {
							dev.path = wideToUtf8(varPath.bstrVal);
						}
						::VariantClear(&varPath);
						propBag->Release();
					}
					if (dev.name.empty()) {
						dev.name = "Camera #" + std::to_string(dev.index);
					}
					list.push_back(std::move(dev));
					moniker->Release();
				}
				enumMon->Release();
			}
			devEnum->Release();
			return list;
		}

		struct ScopedEnvVar {
			std::wstring name;
			bool hadOld = false;
			std::wstring oldVal;
			ScopedEnvVar(const wchar_t* varName, const std::string& newValUtf8) : name(varName) {
				const DWORD len = ::GetEnvironmentVariableW(varName, nullptr, 0);
				if (len > 0) {
					oldVal.resize(len);
					const DWORD got = ::GetEnvironmentVariableW(varName, &oldVal[0], len);
					if (got > 0) {
						oldVal.resize(got);
						hadOld = true;
					}
				}
				const std::wstring newW = utf8ToWide(newValUtf8);
				::SetEnvironmentVariableW(varName, newW.empty() ? nullptr : newW.c_str());
			}
			~ScopedEnvVar() {
				::SetEnvironmentVariableW(name.c_str(), hadOld ? oldVal.c_str() : nullptr);
			}
		};

		void ensureSharedLoadedLocked() {
			if (g_settingsLoaded) return;
			g_settingsLoaded = true;
			CameraSettings loaded;
			if (loadSettingsFromFile(defaultConfigFilePath(), loaded)) {
				g_sharedSettings = std::move(loaded);
			}
		}

		bool openUsbCamera(cv::VideoCapture& cap, const CameraConfig& cfg, CameraOpenResult& outResult,
			const std::atomic<bool>* cancelFlag) {
			const int mjpg = cv::VideoWriter::fourcc('M', 'J', 'P', 'G');

			int msmfIdx = cfg.msmfIndex;
			int dshowIdx = cfg.dshowIndex;
			int fallbackIdx = std::max(0, cfg.usbIndex);

			// Re-resolve indices by devicePath or displayName if they were not populated (e.g. loaded from YAML)
			if (msmfIdx < 0 && dshowIdx < 0 && (!cfg.usbDevicePath.empty() || !cfg.usbDeviceName.empty())) {
				const auto devices = enumerateUsbCameras();
				const std::string wantKey = canonicalDeviceKey(cfg.usbDevicePath);
				for (const auto& d : devices) {
					if (!wantKey.empty() && canonicalDeviceKey(d.devicePath) == wantKey) {
						msmfIdx = d.msmfIndex;
						dshowIdx = d.dshowIndex;
						fallbackIdx = d.fallbackIndex;
						break;
					}
				}
				if (msmfIdx < 0 && dshowIdx < 0 && !cfg.usbDeviceName.empty()) {
					for (const auto& d : devices) {
						if (d.displayName == cfg.usbDeviceName) {
							msmfIdx = d.msmfIndex;
							dshowIdx = d.dshowIndex;
							fallbackIdx = d.fallbackIndex;
							break;
						}
					}
				}
			}

			struct BackendAttempt {
				int index;
				int api;
				const char* name;
			};
			std::vector<BackendAttempt> attempts;
			if (msmfIdx >= 0) {
				attempts.push_back({ msmfIdx, cv::CAP_MSMF, "MSMF" });
			}
			if (dshowIdx >= 0) {
				attempts.push_back({ dshowIdx, cv::CAP_DSHOW, "DSHOW" });
			}
			if (attempts.empty()) {
				attempts.push_back({ fallbackIdx, cv::CAP_MSMF, "MSMF" });
				attempts.push_back({ fallbackIdx, cv::CAP_DSHOW, "DSHOW" });
				attempts.push_back({ fallbackIdx, cv::CAP_ANY, "AUTO" });
			}
			else {
				attempts.push_back({ fallbackIdx, cv::CAP_ANY, "AUTO" });
			}

			auto configureAndWarmup = [&](int w, int h, bool setProps, cv::Mat& outFrame, double& measuredFps) -> bool {
				if (isCanceled(cancelFlag)) return false;
				if (setProps) {
					cap.set(cv::CAP_PROP_FOURCC, static_cast<double>(mjpg));
					cap.set(cv::CAP_PROP_FRAME_WIDTH, static_cast<double>(w));
					cap.set(cv::CAP_PROP_FRAME_HEIGHT, static_cast<double>(h));
					cap.set(cv::CAP_PROP_FPS, 30.0);
				}
				cap.set(cv::CAP_PROP_BUFFERSIZE, 1.0);

				cv::Mat tmp;
				bool gotFirst = false;
				for (int i = 0; i < 12; ++i) {
					if (isCanceled(cancelFlag)) return false;
					if (cap.read(tmp) && !tmp.empty()) {
						gotFirst = true;
						if (i >= 2) break;
					}
				}
				if (!gotFirst || tmp.empty()) return false;

				const int probeFrames = 6;
				int readOk = 0;
				const auto t0 = std::chrono::steady_clock::now();
				for (int i = 0; i < probeFrames; ++i) {
					if (isCanceled(cancelFlag)) return false;
					if (!cap.read(tmp) || tmp.empty()) break;
					++readOk;
				}
				const double elapsedSec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
				measuredFps = (readOk >= 2 && elapsedSec > 1e-4) ? (readOk / elapsedSec) : 0.0;
				outFrame = tmp;
				return !outFrame.empty();
			};

			for (const BackendAttempt& b : attempts) {
				if (isCanceled(cancelFlag)) {
					cap.release();
					outResult.errorMessage = "ยกเลิกการเชื่อมต่อแล้ว";
					return false;
				}
				if (!cap.open(b.index, b.api)) continue;

				cv::Mat frame;
				double fps = 0.0;

				if (cfg.usbResolution == UsbResolution::AutoOptimal) {
					if (configureAndWarmup(1280, 720, true, frame, fps)) {
						if (fps >= 25.0) {
							outResult.ok = true;
							outResult.firstFrame = frame;
							outResult.backend = b.name;
							outResult.measuredFps = fps;
							return true;
						}
						cv::Mat frameSd;
						double fpsSd = 0.0;
						if (configureAndWarmup(640, 480, true, frameSd, fpsSd)) {
							outResult.ok = true;
							outResult.firstFrame = frameSd;
							outResult.backend = b.name;
							outResult.measuredFps = fpsSd;
							return true;
						}
						if (!isCanceled(cancelFlag)) {
							outResult.ok = true;
							outResult.firstFrame = frame;
							outResult.backend = b.name;
							outResult.measuredFps = fps;
							return true;
						}
					}
					else if (!isCanceled(cancelFlag) && configureAndWarmup(640, 480, true, frame, fps)) {
						outResult.ok = true;
						outResult.firstFrame = frame;
						outResult.backend = b.name;
						outResult.measuredFps = fps;
						return true;
					}
				}
				else {
					int reqW = 1280;
					int reqH = 720;
					if (cfg.usbResolution == UsbResolution::Fhd1080p) { reqW = 1920; reqH = 1080; }
					else if (cfg.usbResolution == UsbResolution::Sd480p) { reqW = 640; reqH = 480; }

					if (configureAndWarmup(reqW, reqH, true, frame, fps)) {
						outResult.ok = true;
						outResult.firstFrame = frame;
						outResult.backend = b.name;
						outResult.measuredFps = fps;
						return true;
					}
				}

				// Fallback: try driver default properties (helps Virtual Cameras that reject FOURCC/size changes)
				if (!isCanceled(cancelFlag) && configureAndWarmup(0, 0, false, frame, fps)) {
					outResult.ok = true;
					outResult.firstFrame = frame;
					outResult.backend = b.name;
					outResult.measuredFps = fps;
					return true;
				}

				cap.release();
			}

			if (isCanceled(cancelFlag)) {
				outResult.errorMessage = "ยกเลิกการเชื่อมต่อแล้ว";
			}
			else {
				outResult.errorMessage = "เปิดกล้อง USB/Virtual ไม่ได้ (กล้องอาจถูกใช้งานอยู่ เช่นในอีกหน้าจอ หรือยังไม่ได้เชื่อมต่อ)";
			}
			return false;
		}

		bool openIpCamera(cv::VideoCapture& cap, const CameraConfig& cfg, CameraOpenResult& outResult,
			const std::atomic<bool>* cancelFlag) {
			std::string validationErr;
			if (!validateIpUrl(cfg.ipUrl, validationErr)) {
				outResult.errorMessage = validationErr;
				return false;
			}
			if (isCanceled(cancelFlag)) {
				outResult.errorMessage = "ยกเลิกการเชื่อมต่อแล้ว";
				return false;
			}

			const std::string effectiveUrl = buildEffectiveUrl(cfg.ipUrl, cfg.ipUsername, cfg.ipPassword);
			const std::string lowUrl = toLowerAscii(trimCopy(cfg.ipUrl));
			const bool isRtsp = (lowUrl.rfind("rtsp://", 0) == 0 || lowUrl.rfind("rtsps://", 0) == 0);
			const int timeoutMs = std::clamp(cfg.timeoutMs, 2000, 30000);
			const long long timeoutUs = static_cast<long long>(timeoutMs) * 1000LL;

			std::ostringstream ffmpegOpts;
			std::string backendLabel = isRtsp ? "FFMPEG/RTSP" : "FFMPEG/HTTP";
			if (isRtsp) {
				if (cfg.rtspTransport == RtspTransport::Tcp) {
					ffmpegOpts << "rtsp_transport;tcp|";
					backendLabel = "FFMPEG/TCP";
				}
				else if (cfg.rtspTransport == RtspTransport::Udp) {
					ffmpegOpts << "rtsp_transport;udp|";
					backendLabel = "FFMPEG/UDP";
				}
				ffmpegOpts << "stimeout;" << timeoutUs << "|rw_timeout;" << timeoutUs << "|max_delay;500000";
			}
			else {
				ffmpegOpts << "rw_timeout;" << timeoutUs;
			}

			bool opened = false;
			const auto openStart = std::chrono::steady_clock::now();
			{
				std::lock_guard<std::mutex> envLock(g_ffmpegEnvMutex);
				if (isCanceled(cancelFlag)) {
					outResult.errorMessage = "ยกเลิกการเชื่อมต่อแล้ว";
					return false;
				}
				ScopedEnvVar guard(L"OPENCV_FFMPEG_CAPTURE_OPTIONS", ffmpegOpts.str());
				const int readTimeoutMs = std::min(timeoutMs, 4000);
				std::vector<int> params = {
					cv::CAP_PROP_OPEN_TIMEOUT_MSEC, timeoutMs,
					cv::CAP_PROP_READ_TIMEOUT_MSEC, readTimeoutMs
				};
				bool paramsUnsupported = false;
				try {
					opened = cap.open(effectiveUrl, cv::CAP_FFMPEG, params);
				}
				catch (const cv::Exception&) {
					opened = false;
					paramsUnsupported = true;
				}
				if (paramsUnsupported && !isCanceled(cancelFlag)) {
					try {
						opened = cap.open(effectiveUrl, cv::CAP_FFMPEG);
					}
					catch (const cv::Exception&) {
						opened = false;
					}
				}
			}

			if (isCanceled(cancelFlag)) {
				cap.release();
				outResult.errorMessage = "ยกเลิกการเชื่อมต่อแล้ว";
				return false;
			}

			if (!opened || !cap.isOpened()) {
				cap.release();
				const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
					std::chrono::steady_clock::now() - openStart).count();
				if (elapsedMs + 400 >= timeoutMs) {
					outResult.errorMessage = "หมดเวลาการเชื่อมต่อ IP Camera (" + std::to_string(timeoutMs / 1000) +
						" วินาที) — ตรวจสอบ IP, พอร์ต และเครือข่าย";
				}
				else {
					outResult.errorMessage = "เชื่อมต่อ IP Camera ไม่สำเร็จ — ตรวจสอบ URL, ชื่อผู้ใช้/รหัสผ่าน หรือโปรโตคอล TCP/UDP";
				}
				return false;
			}

			cap.set(cv::CAP_PROP_BUFFERSIZE, 1.0);

			cv::Mat frame;
			bool gotFrame = false;
			for (int i = 0; i < 6; ++i) {
				if (isCanceled(cancelFlag)) {
					cap.release();
					outResult.errorMessage = "ยกเลิกการเชื่อมต่อแล้ว";
					return false;
				}
				if (cap.read(frame) && !frame.empty()) {
					gotFrame = true;
					break;
				}
				const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
					std::chrono::steady_clock::now() - openStart).count();
				if (elapsedMs >= timeoutMs) break;
			}

			if (!gotFrame || frame.empty()) {
				cap.release();
				outResult.errorMessage = "เชื่อมต่อ IP Camera ได้แต่ไม่ได้รับภาพ — ตรวจสอบเส้นทางสตรีม (Stream Path) หรือ Codec";
				return false;
			}

			double fps = cap.get(cv::CAP_PROP_FPS);
			if (!(fps >= 1.0 && fps <= 120.0)) {
				fps = 0.0;
			}

			outResult.ok = true;
			outResult.firstFrame = frame;
			outResult.backend = backendLabel;
			outResult.measuredFps = fps;
			return true;
		}

	} // anonymous namespace

	// -----------------------------------------------------------------------
	// Enumeration
	// -----------------------------------------------------------------------

	std::vector<UsbCameraDevice> enumerateUsbCameras() {
		ScopedComInit com;
		const std::vector<RawEnumDevice> msmf = enumerateMsmfDevices();
		const std::vector<RawEnumDevice> dshow = enumerateDshowDevices();

		std::vector<UsbCameraDevice> merged;
		merged.reserve(std::max(msmf.size(), dshow.size()));

		for (const auto& m : msmf) {
			UsbCameraDevice dev;
			dev.displayName = m.name;
			dev.devicePath = m.path;
			dev.msmfIndex = m.index;
			dev.dshowIndex = -1;
			dev.fallbackIndex = m.index;
			merged.push_back(std::move(dev));
		}

		// Track name occurrences so two identical cameras without paths map deterministically.
		std::vector<bool> mergedMatched(merged.size(), false);
		for (const auto& ds : dshow) {
			const std::string dsKey = canonicalDeviceKey(ds.path);
			int matchIdx = -1;

			if (!dsKey.empty()) {
				for (size_t i = 0; i < merged.size(); ++i) {
					if (!mergedMatched[i] && !merged[i].devicePath.empty() &&
						canonicalDeviceKey(merged[i].devicePath) == dsKey) {
						matchIdx = static_cast<int>(i);
						break;
					}
				}
			}
			if (matchIdx < 0) {
				const std::string dsNameLow = toLowerAscii(ds.name);
				for (size_t i = 0; i < merged.size(); ++i) {
					if (!mergedMatched[i] && toLowerAscii(merged[i].displayName) == dsNameLow) {
						matchIdx = static_cast<int>(i);
						break;
					}
				}
			}

			if (matchIdx >= 0) {
				mergedMatched[static_cast<size_t>(matchIdx)] = true;
				merged[static_cast<size_t>(matchIdx)].dshowIndex = ds.index;
			}
			else {
				UsbCameraDevice dev;
				dev.displayName = ds.name;
				dev.devicePath = ds.path;
				dev.msmfIndex = -1;
				dev.dshowIndex = ds.index;
				dev.fallbackIndex = ds.index;
				merged.push_back(std::move(dev));
				mergedMatched.push_back(true);
			}
		}

		return merged;
	}

	// -----------------------------------------------------------------------
	// Webcam type (built-in laptop / USB / virtual) for the camera picker
	// -----------------------------------------------------------------------

	namespace {
		// "\\?\usb#vid_322e&pid_2122&mi_00#6&1fb..#{guid}\global" (also inside "@device:pnp:...") -> PnP instance id.
		std::wstring instanceIdFromPath(const std::string& path) {
			const size_t start = path.find("\\\\?\\");
			if (start == std::string::npos) return std::wstring();
			const size_t end = path.find("#{", start);
			if (end == std::string::npos) return std::wstring();
			std::wstring id;
			for (size_t i = start + 4; i < end; ++i) id += (path[i] == '#') ? L'\\' : static_cast<wchar_t>(path[i]);
			return id;
		}

		// Windows' own internal-vs-external decision (what Device Manager uses): devices built into the
		// computer live in the local machine container; plug-in USB webcams get their own container.
		bool isInLocalMachineContainer(const std::wstring& instanceId) {
			DEVINST inst = 0;
			if (instanceId.empty() || CM_Locate_DevNodeW(&inst, const_cast<DEVINSTID_W>(instanceId.c_str()), CM_LOCATE_DEVNODE_NORMAL) != CR_SUCCESS) {
				return false;
			}
			DEVPROPTYPE type = 0;
			DEVPROP_BOOLEAN value = DEVPROP_FALSE;
			ULONG size = sizeof(value);
			const CONFIGRET cr = CM_Get_DevNode_PropertyW(inst, &DEVPKEY_Device_InLocalMachineContainer, &type,
				reinterpret_cast<PBYTE>(&value), &size, 0);
			return cr == CR_SUCCESS && type == DEVPROP_TYPE_BOOLEAN && value == DEVPROP_TRUE;
		}
	}

	UsbCameraType classifyCamera(const UsbCameraDevice& dev) {
		const std::string name = toLowerAscii(dev.displayName);
		const std::string path = toLowerAscii(dev.devicePath);
		for (const char* v : { "obs", "virtual", "droidcam", "iriun", "ndi", "snap camera", "manycam", "xsplit", "epoccam", "camo" }) {
			if (name.find(v) != std::string::npos) return UsbCameraType::Virtual;
		}
		if (path.find("\\\\?\\") == std::string::npos) return UsbCameraType::Virtual; // software filter, no hardware path
		for (const char* b : { "integrated", "built-in", "internal", "facetime", "front camera", "rear camera", "ir camera" }) {
			if (name.find(b) != std::string::npos) return UsbCameraType::BuiltIn;
		}
		return isInLocalMachineContainer(instanceIdFromPath(dev.devicePath)) ? UsbCameraType::BuiltIn : UsbCameraType::Usb;
	}

	std::string cameraTypeLabel(UsbCameraType type) {
		switch (type) {
		case UsbCameraType::BuiltIn: return "กล้องในตัว (Laptop)";
		case UsbCameraType::Virtual: return "กล้องเสมือน (OBS ฯลฯ)";
		default: return "USB Webcam";
		}
	}

	// -----------------------------------------------------------------------
	// URL Validation, Credentials & Formatting
	// -----------------------------------------------------------------------

	bool validateIpUrl(const std::string& url, std::string& errorOut) {
		errorOut.clear();
		const std::string trimmed = trimCopy(url);
		if (trimmed.empty()) {
			errorOut = "กรุณากรอก URL ของกล้อง IP (เช่น rtsp://... หรือ http://...)";
			return false;
		}
		const std::string low = toLowerAscii(trimmed);
		const size_t schemePos = low.find("://");
		if (schemePos == std::string::npos) {
			errorOut = "รูปแบบ URL ไม่ถูกต้อง — ต้องขึ้นต้นด้วย rtsp://, rtsps://, http:// หรือ https://";
			return false;
		}
		const std::string scheme = low.substr(0, schemePos);
		if (scheme != "rtsp" && scheme != "rtsps" && scheme != "http" && scheme != "https") {
			errorOut = "รองรับเฉพาะโปรโตคอล rtsp://, rtsps://, http:// และ https://";
			return false;
		}
		const std::string rest = trimmed.substr(schemePos + 3);
		if (rest.empty() || rest[0] == '/' || rest[0] == '?' || rest[0] == '#') {
			errorOut = "ไม่พบชื่อโฮสต์หรือ IP Address ใน URL";
			return false;
		}
		for (unsigned char c : trimmed) {
			if (c < 0x20 || c == ' ') {
				errorOut = "URL ต้องไม่มีช่องว่างหรืออักขระขึ้นบรรทัดใหม่";
				return false;
			}
		}
		return true;
	}

	std::string buildEffectiveUrl(const std::string& rawUrl, const std::string& username, const std::string& password) {
		const std::string trimmed = trimCopy(rawUrl);
		const std::string userTrim = trimCopy(username);
		if (userTrim.empty() && password.empty()) {
			return trimmed;
		}
		const size_t schemePos = trimmed.find("://");
		if (schemePos == std::string::npos) {
			return trimmed;
		}
		const std::string prefix = trimmed.substr(0, schemePos + 3);
		const std::string afterScheme = trimmed.substr(schemePos + 3);
		const size_t slashPos = afterScheme.find_first_of("/?#");
		std::string authority = (slashPos == std::string::npos) ? afterScheme : afterScheme.substr(0, slashPos);
		const std::string suffix = (slashPos == std::string::npos) ? std::string() : afterScheme.substr(slashPos);

		// Remove any existing userinfo@ from authority before injecting explicit credentials
		const size_t atPos = authority.rfind('@');
		if (atPos != std::string::npos) {
			authority = authority.substr(atPos + 1);
		}

		std::string userInfo = percentEncodeUserInfo(userTrim);
		if (!password.empty()) {
			userInfo += ":";
			userInfo += percentEncodeUserInfo(password);
		}
		return prefix + userInfo + "@" + authority + suffix;
	}

	std::string maskUrlCredentials(const std::string& url) {
		const std::string trimmed = trimCopy(url);
		const size_t schemePos = trimmed.find("://");
		if (schemePos == std::string::npos) return trimmed;

		const std::string prefix = trimmed.substr(0, schemePos + 3);
		const std::string afterScheme = trimmed.substr(schemePos + 3);
		const size_t slashPos = afterScheme.find_first_of("/?#");
		const std::string authority = (slashPos == std::string::npos) ? afterScheme : afterScheme.substr(0, slashPos);
		const std::string suffix = (slashPos == std::string::npos) ? std::string() : afterScheme.substr(slashPos);

		const size_t atPos = authority.rfind('@');
		if (atPos == std::string::npos) return trimmed;

		const std::string userInfo = authority.substr(0, atPos);
		const std::string hostPort = authority.substr(atPos + 1);
		const size_t colonPos = userInfo.find(':');
		if (colonPos == std::string::npos) {
			return trimmed; // username only, no password to mask
		}
		return prefix + userInfo.substr(0, colonPos) + ":***@" + hostPort + suffix;
	}

	std::string stripUrlPassword(const std::string& url) {
		const std::string trimmed = trimCopy(url);
		const size_t schemePos = trimmed.find("://");
		if (schemePos == std::string::npos) return trimmed;

		const std::string prefix = trimmed.substr(0, schemePos + 3);
		const std::string afterScheme = trimmed.substr(schemePos + 3);
		const size_t slashPos = afterScheme.find_first_of("/?#");
		const std::string authority = (slashPos == std::string::npos) ? afterScheme : afterScheme.substr(0, slashPos);
		const std::string suffix = (slashPos == std::string::npos) ? std::string() : afterScheme.substr(slashPos);

		const size_t atPos = authority.rfind('@');
		if (atPos == std::string::npos) return trimmed;

		const std::string userInfo = authority.substr(0, atPos);
		const std::string hostPort = authority.substr(atPos + 1);
		const size_t colonPos = userInfo.find(':');
		if (colonPos == std::string::npos) {
			return trimmed;
		}
		const std::string userOnly = userInfo.substr(0, colonPos);
		if (userOnly.empty()) {
			return prefix + hostPort + suffix;
		}
		return prefix + userOnly + "@" + hostPort + suffix;
	}

	std::string describeCamera(const CameraConfig& cfg) {
		if (cfg.kind == CameraKind::Usb) {
			if (!cfg.usbDeviceName.empty()) {
				return cfg.usbDeviceName;
			}
			return "USB Camera #" + std::to_string(std::max(0, cfg.usbIndex));
		}
		const std::string masked = maskUrlCredentials(cfg.ipUrl);
		if (!cfg.ipName.empty()) {
			return "IP: " + cfg.ipName;
		}
		return masked.empty() ? "IP Camera" : ("IP: " + masked);
	}

	std::string resolutionLabel(UsbResolution res) {
		switch (res) {
		case UsbResolution::Fhd1080p:    return "1920x1080";
		case UsbResolution::Hd720p:      return "1280x720";
		case UsbResolution::Sd480p:      return "640x480";
		case UsbResolution::AutoOptimal:
		default:                         return "Auto";
		}
	}

	std::string transportLabel(RtspTransport transport) {
		switch (transport) {
		case RtspTransport::Udp:  return "UDP";
		case RtspTransport::Auto: return "AUTO";
		case RtspTransport::Tcp:
		default:                  return "TCP";
		}
	}

	// -----------------------------------------------------------------------
	// DPAPI Credential Protection
	// -----------------------------------------------------------------------

	static const char kDpapiPrefix[] = "dpapi:";
	static const char kDpapiEntropy[] = "UniformAccessGuard.CameraConfig.v1";

	std::string protectSecret(const std::string& plaintext) {
		if (plaintext.empty()) return std::string();

		DATA_BLOB inBlob{};
		inBlob.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(plaintext.data()));
		inBlob.cbData = static_cast<DWORD>(plaintext.size());

		DATA_BLOB entropyBlob{};
		entropyBlob.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(kDpapiEntropy));
		entropyBlob.cbData = static_cast<DWORD>(std::strlen(kDpapiEntropy));

		DATA_BLOB outBlob{};
		if (!::CryptProtectData(&inBlob, L"UniformAccessGuardCamera", &entropyBlob, nullptr, nullptr,
			CRYPTPROTECT_UI_FORBIDDEN, &outBlob)) {
			return std::string();
		}

		std::string encoded = std::string(kDpapiPrefix) + base64Encode(outBlob.pbData, outBlob.cbData);
		::SecureZeroMemory(outBlob.pbData, outBlob.cbData);
		::LocalFree(outBlob.pbData);
		return encoded;
	}

	std::string unprotectSecret(const std::string& encoded) {
		if (encoded.empty()) return std::string();
		const size_t prefixLen = std::strlen(kDpapiPrefix);
		if (encoded.size() <= prefixLen || encoded.compare(0, prefixLen, kDpapiPrefix) != 0) {
			return std::string();
		}

		std::vector<unsigned char> cipher;
		if (!base64Decode(encoded.substr(prefixLen), cipher) || cipher.empty()) {
			return std::string();
		}

		DATA_BLOB inBlob{};
		inBlob.pbData = cipher.data();
		inBlob.cbData = static_cast<DWORD>(cipher.size());

		DATA_BLOB entropyBlob{};
		entropyBlob.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(kDpapiEntropy));
		entropyBlob.cbData = static_cast<DWORD>(std::strlen(kDpapiEntropy));

		DATA_BLOB outBlob{};
		if (!::CryptUnprotectData(&inBlob, nullptr, &entropyBlob, nullptr, nullptr,
			CRYPTPROTECT_UI_FORBIDDEN, &outBlob)) {
			return std::string();
		}

		std::string plain(reinterpret_cast<const char*>(outBlob.pbData), outBlob.cbData);
		::SecureZeroMemory(outBlob.pbData, outBlob.cbData);
		::LocalFree(outBlob.pbData);
		return plain;
	}

	// -----------------------------------------------------------------------
	// Camera Opening
	// -----------------------------------------------------------------------

	bool openCamera(cv::VideoCapture& cap, const CameraConfig& cfg, CameraOpenResult& outResult) {
		return openCamera(cap, cfg, outResult, nullptr);
	}

	bool openCamera(cv::VideoCapture& cap, const CameraConfig& cfg, CameraOpenResult& outResult,
		const std::atomic<bool>* cancelFlag) {
		outResult = CameraOpenResult{};
		if (cap.isOpened()) cap.release();

		if (cfg.kind == CameraKind::Ip) {
			return openIpCamera(cap, cfg, outResult, cancelFlag);
		}
		return openUsbCamera(cap, cfg, outResult, cancelFlag);
	}

	// -----------------------------------------------------------------------
	// AsyncCameraOpener (Background Test/Connect with Instant UI Cancel)
	// -----------------------------------------------------------------------

	struct AsyncCameraOpener::Impl {
		struct Task {
			std::atomic<bool> cancelRequested{ false };
			std::atomic<bool> done{ false };
			bool keepCaptureOpen = false;
			CameraConfig cfg;
			cv::VideoCapture cap;
			CameraOpenResult result;
		};
		std::shared_ptr<Task> current;
	};

	AsyncCameraOpener::AsyncCameraOpener() : m_impl(new Impl()) {}

	AsyncCameraOpener::~AsyncCameraOpener() {
		cancel();
		delete m_impl;
		m_impl = nullptr;
	}

	void AsyncCameraOpener::start(const CameraConfig& cfg, bool keepCaptureOpen) {
		cancel();
		if (m_impl == nullptr) return;

		auto task = std::make_shared<Impl::Task>();
		task->cfg = cfg;
		task->keepCaptureOpen = keepCaptureOpen;
		m_impl->current = task;

		std::thread([task]() {
			openCamera(task->cap, task->cfg, task->result, &task->cancelRequested);
			if (task->cancelRequested.load(std::memory_order_acquire) || !task->keepCaptureOpen || !task->result.ok) {
				if (task->cap.isOpened()) task->cap.release();
			}
			task->done.store(true, std::memory_order_release);
		}).detach();
	}

	void AsyncCameraOpener::cancel() {
		if (m_impl == nullptr || !m_impl->current) return;
		m_impl->current->cancelRequested.store(true, std::memory_order_release);
		m_impl->current.reset();
	}

	bool AsyncCameraOpener::isBusy() const {
		return m_impl != nullptr && static_cast<bool>(m_impl->current);
	}

	bool AsyncCameraOpener::pollResult(cv::VideoCapture& outCap, CameraOpenResult& outResult,
		CameraConfig& outConfig, bool& outWasConnect) {
		if (m_impl == nullptr || !m_impl->current) return false;
		auto task = m_impl->current;
		if (!task->done.load(std::memory_order_acquire)) return false;

		m_impl->current.reset();
		outWasConnect = task->keepCaptureOpen;
		outConfig = task->cfg;
		outResult = std::move(task->result);
		if (outWasConnect && outResult.ok && task->cap.isOpened()) {
			outCap = task->cap;
		}
		else {
			if (outCap.isOpened()) outCap.release();
			if (task->cap.isOpened()) task->cap.release();
		}
		return true;
	}

	// -----------------------------------------------------------------------
	// YAML Persistence (<ExeDir>\camera_config.yml)
	// -----------------------------------------------------------------------

	std::string defaultConfigFilePath() {
		wchar_t modulePath[MAX_PATH] = {};
		const DWORD len = ::GetModuleFileNameW(nullptr, modulePath, MAX_PATH);
		if (len == 0 || len >= MAX_PATH) {
			return "camera_config.yml";
		}
		std::wstring dir(modulePath, len);
		const size_t slash = dir.find_last_of(L"\\/");
		if (slash != std::wstring::npos) {
			dir = dir.substr(0, slash + 1);
		}
		return wideToUtf8((dir + L"camera_config.yml").c_str());
	}

	bool saveSettingsToFile(const std::string& filePath, const CameraSettings& settings) {
		if (filePath.empty()) return false;
		try {
			cv::FileStorage fs(".yml", cv::FileStorage::WRITE | cv::FileStorage::MEMORY);
			if (!fs.isOpened()) return false;

			const CameraConfig& c = settings.lastCamera;
			fs << "version" << 1;
			fs << "lastKind" << static_cast<int>(c.kind);
			fs << "usbIndex" << c.usbIndex;
			fs << "usbDeviceName" << c.usbDeviceName;
			fs << "usbDevicePath" << c.usbDevicePath;
			fs << "usbResolution" << static_cast<int>(c.usbResolution);

			const std::string safeLastUrl = c.ipRememberPassword ? c.ipUrl : stripUrlPassword(c.ipUrl);
			const std::string encLastPass = (c.ipRememberPassword && !c.ipPassword.empty())
				? protectSecret(c.ipPassword) : std::string();
			fs << "ipName" << c.ipName;
			fs << "ipUrl" << safeLastUrl;
			fs << "ipUsername" << c.ipUsername;
			fs << "ipPasswordEnc" << encLastPass;
			fs << "ipRememberPassword" << (c.ipRememberPassword ? 1 : 0);
			fs << "rtspTransport" << static_cast<int>(c.rtspTransport);
			fs << "timeoutMs" << c.timeoutMs;

			fs << "presets" << "[";
			for (const IpCameraPreset& p : settings.presets) {
				const std::string safeUrl = p.rememberPassword ? p.url : stripUrlPassword(p.url);
				const std::string encPass = (p.rememberPassword && !p.password.empty())
					? protectSecret(p.password) : std::string();
				fs << "{";
				fs << "name" << p.name;
				fs << "url" << safeUrl;
				fs << "username" << p.username;
				fs << "passwordEnc" << encPass;
				fs << "rememberPassword" << (p.rememberPassword ? 1 : 0);
				fs << "transport" << static_cast<int>(p.transport);
				fs << "}";
			}
			fs << "]";

			const std::string yaml = fs.releaseAndGetString();
			return writeFileUtf8Path(filePath, yaml);
		}
		catch (const cv::Exception&) {
			return false;
		}
	}

	bool loadSettingsFromFile(const std::string& filePath, CameraSettings& outSettings) {
		outSettings = CameraSettings{};
		if (filePath.empty()) return false;
		std::string yaml;
		if (!readFileUtf8Path(filePath, yaml) || yaml.empty()) {
			return false;
		}
		try {
			cv::FileStorage fs(yaml, cv::FileStorage::READ | cv::FileStorage::MEMORY);
			if (!fs.isOpened()) return false;

			CameraConfig& c = outSettings.lastCamera;
			int kindInt = 0;
			if (!fs["lastKind"].empty()) fs["lastKind"] >> kindInt;
			c.kind = (kindInt == static_cast<int>(CameraKind::Ip)) ? CameraKind::Ip : CameraKind::Usb;

			if (!fs["usbIndex"].empty()) fs["usbIndex"] >> c.usbIndex;
			if (!fs["usbDeviceName"].empty()) fs["usbDeviceName"] >> c.usbDeviceName;
			if (!fs["usbDevicePath"].empty()) fs["usbDevicePath"] >> c.usbDevicePath;
			int resInt = 0;
			if (!fs["usbResolution"].empty()) fs["usbResolution"] >> resInt;
			if (resInt >= 0 && resInt <= static_cast<int>(UsbResolution::Sd480p)) {
				c.usbResolution = static_cast<UsbResolution>(resInt);
			}

			if (!fs["ipName"].empty()) fs["ipName"] >> c.ipName;
			if (!fs["ipUrl"].empty()) fs["ipUrl"] >> c.ipUrl;
			if (!fs["ipUsername"].empty()) fs["ipUsername"] >> c.ipUsername;
			int remInt = 1;
			if (!fs["ipRememberPassword"].empty()) fs["ipRememberPassword"] >> remInt;
			c.ipRememberPassword = (remInt != 0);
			std::string encLastPass;
			if (!fs["ipPasswordEnc"].empty()) fs["ipPasswordEnc"] >> encLastPass;
			c.ipPassword = c.ipRememberPassword ? unprotectSecret(encLastPass) : std::string();

			int transInt = 0;
			if (!fs["rtspTransport"].empty()) fs["rtspTransport"] >> transInt;
			if (transInt >= 0 && transInt <= static_cast<int>(RtspTransport::Auto)) {
				c.rtspTransport = static_cast<RtspTransport>(transInt);
			}
			if (!fs["timeoutMs"].empty()) {
				fs["timeoutMs"] >> c.timeoutMs;
				c.timeoutMs = std::clamp(c.timeoutMs, 2000, 30000);
			}

			cv::FileNode presetsNode = fs["presets"];
			if (presetsNode.type() == cv::FileNode::SEQ) {
				for (auto it = presetsNode.begin(); it != presetsNode.end(); ++it) {
					IpCameraPreset p;
					const cv::FileNode n = *it;
					if (!n["name"].empty()) n["name"] >> p.name;
					if (!n["url"].empty()) n["url"] >> p.url;
					if (!n["username"].empty()) n["username"] >> p.username;
					int pRem = 1;
					if (!n["rememberPassword"].empty()) n["rememberPassword"] >> pRem;
					p.rememberPassword = (pRem != 0);
					std::string pEnc;
					if (!n["passwordEnc"].empty()) n["passwordEnc"] >> pEnc;
					p.password = p.rememberPassword ? unprotectSecret(pEnc) : std::string();
					int pTrans = 0;
					if (!n["transport"].empty()) n["transport"] >> pTrans;
					if (pTrans >= 0 && pTrans <= static_cast<int>(RtspTransport::Auto)) {
						p.transport = static_cast<RtspTransport>(pTrans);
					}
					if (!p.url.empty()) {
						outSettings.presets.push_back(std::move(p));
					}
				}
			}
			fs.release();
			return true;
		}
		catch (const cv::Exception&) {
			return false;
		}
	}

	CameraSettings getSharedSettings() {
		std::lock_guard<std::mutex> lock(g_settingsMutex);
		ensureSharedLoadedLocked();
		return g_sharedSettings;
	}

	void updateLastCamera(const CameraConfig& cfg, bool persistToDisk) {
		CameraSettings copyToSave;
		{
			std::lock_guard<std::mutex> lock(g_settingsMutex);
			ensureSharedLoadedLocked();
			g_sharedSettings.lastCamera = cfg;
			copyToSave = g_sharedSettings;
		}
		if (persistToDisk) {
			saveSettingsToFile(defaultConfigFilePath(), copyToSave);
		}
	}

	void upsertIpPreset(const IpCameraPreset& preset, bool persistToDisk) {
		if (trimCopy(preset.url).empty()) return;
		CameraSettings copyToSave;
		{
			std::lock_guard<std::mutex> lock(g_settingsMutex);
			ensureSharedLoadedLocked();
			IpCameraPreset clean = preset;
			clean.url = trimCopy(clean.url);
			clean.name = trimCopy(clean.name);
			clean.username = trimCopy(clean.username);
			if (clean.name.empty()) {
				clean.name = maskUrlCredentials(clean.url);
			}

			bool updated = false;
			for (auto& existing : g_sharedSettings.presets) {
				if ((!clean.name.empty() && existing.name == clean.name) || existing.url == clean.url) {
					existing = clean;
					updated = true;
					break;
				}
			}
			if (!updated) {
				g_sharedSettings.presets.insert(g_sharedSettings.presets.begin(), clean);
				if (g_sharedSettings.presets.size() > 20) {
					g_sharedSettings.presets.resize(20);
				}
			}
			copyToSave = g_sharedSettings;
		}
		if (persistToDisk) {
			saveSettingsToFile(defaultConfigFilePath(), copyToSave);
		}
	}

	void removeIpPreset(const std::string& nameOrUrl, bool persistToDisk) {
		if (nameOrUrl.empty()) return;
		CameraSettings copyToSave;
		{
			std::lock_guard<std::mutex> lock(g_settingsMutex);
			ensureSharedLoadedLocked();
			auto& v = g_sharedSettings.presets;
			v.erase(std::remove_if(v.begin(), v.end(), [&](const IpCameraPreset& p) {
				return p.name == nameOrUrl || p.url == nameOrUrl;
			}), v.end());
			copyToSave = g_sharedSettings;
		}
		if (persistToDisk) {
			saveSettingsToFile(defaultConfigFilePath(), copyToSave);
		}
	}

	// -----------------------------------------------------------------------
	// LiveFrameGrabber (Non-blocking background reader for Form 2)
	// -----------------------------------------------------------------------

	struct LiveFrameGrabber::Impl {
		std::thread worker;
		std::atomic<bool> running{ false };
		std::atomic<bool> stopRequested{ false };
		std::mutex mutex;
		std::condition_variable cv;
		cv::Mat latestFrame;
		unsigned long long seq = 0;
		bool streamLost = false;
	};

	LiveFrameGrabber::LiveFrameGrabber() : m_impl(new Impl()) {}

	LiveFrameGrabber::~LiveFrameGrabber() {
		stop();
		delete m_impl;
		m_impl = nullptr;
	}

	void LiveFrameGrabber::start(cv::VideoCapture* cap, const cv::Mat& seedFrame) {
		stop();
		if (cap == nullptr || !cap->isOpened()) return;

		Impl* d = m_impl;
		{
			std::lock_guard<std::mutex> lock(d->mutex);
			d->latestFrame = seedFrame;
			d->seq = seedFrame.empty() ? 0 : 1;
			d->streamLost = false;
		}
		d->stopRequested.store(false, std::memory_order_release);
		d->running.store(true, std::memory_order_release);

		d->worker = std::thread([d, cap]() {
			int consecutiveEmpty = 0;
			while (!d->stopRequested.load(std::memory_order_acquire)) {
				cv::Mat frame;
				if (!cap->read(frame) || frame.empty()) {
					if (d->stopRequested.load(std::memory_order_acquire)) break;
					if (++consecutiveEmpty <= 5) {
						std::unique_lock<std::mutex> lk(d->mutex);
						d->cv.wait_for(lk, std::chrono::milliseconds(15), [d]() {
							return d->stopRequested.load(std::memory_order_acquire);
						});
						continue;
					}
					{
						std::lock_guard<std::mutex> lock(d->mutex);
						d->streamLost = true;
					}
					break;
				}
				consecutiveEmpty = 0;
				{
					std::lock_guard<std::mutex> lock(d->mutex);
					d->latestFrame = frame;
					++d->seq;
				}
			}
		});
	}

	void LiveFrameGrabber::stop() {
		if (m_impl == nullptr) return;
		Impl* d = m_impl;
		d->stopRequested.store(true, std::memory_order_release);
		d->cv.notify_all();
		if (d->worker.joinable()) d->worker.join();
		d->running.store(false, std::memory_order_release);
	}

	bool LiveFrameGrabber::isRunning() const {
		return m_impl != nullptr && m_impl->running.load(std::memory_order_acquire);
	}

	bool LiveFrameGrabber::fetchLatest(cv::Mat& outFrame, unsigned long long& outSeq, bool& outStreamLost) {
		if (m_impl == nullptr) return false;
		std::lock_guard<std::mutex> lock(m_impl->mutex);
		outFrame = m_impl->latestFrame;
		outSeq = m_impl->seq;
		outStreamLost = m_impl->streamLost;
		return !outFrame.empty() || outStreamLost;
	}

} // namespace CameraManager
