# Uniform Access Guard

ระบบควบคุมการเข้าพื้นที่หวงห้ามด้วยการตรวจจับคนและตรวจสอบเสื้อยูนิฟอร์มอัตโนมัติ  
พัฒนาด้วย **C++/CLI Windows Forms (.NET Framework 4.8)** ร่วมกับ **OpenCV** บน **Visual Studio 2026**

---

## ภาพรวมระบบ (Overview)

โปรแกรมแบ่งการทำงานออกเป็น 3 หน้าจอ (Windows Forms) ที่แชร์ข้อมูลผ่านคลาสกลาง `AppState` (Native C++ Singleton):

| Form | ไฟล์หลัก | ผู้รับผิดชอบ | สถานะ | รายละเอียด |
| :--- | :--- | :---: | :---: | :--- |
| **Form 1: Monitor** | `MonitorForm.h / .cpp`<br>`MonitorVision.h / .cpp` | คนที่ 1 | พร้อมใช้งาน | เปิดภาพ/วิดีโอ/Webcam, ตรวจจับคน (YOLOv8n), วาดโซนหวงห้าม (`inZone`), เรียกตรวจเสื้อ + `raiseAlert()` ทุกเฟรม |
| **Form 2: Uniform Setup** | `UniformSetupForm.h / .cpp`<br>`UniformAnalysis.h / .cpp` | คนที่ 2 | พร้อมใช้งาน | โหลดภาพ/ถ่ายจากกล้อง, ลาก ROI เสื้อตัวอย่าง, วิเคราะห์ 2D H-S Histogram, ปรับ Threshold, ทดสอบกับภาพอื่น และบันทึกอ้างอิง |
| **Form 3: Alert Log** | `AlertLogForm.h / .cpp`<br>`AlertSystem.h / .cpp` | คนที่ 3 | พร้อมใช้งาน | แจ้งเตือนเมื่อผิดติดกัน ≥ 5 เฟรม (`raiseAlert`), เสียงเตือน, บันทึกภาพหลักฐาน, กราฟสถิติ และส่งออก CSV (UTF-8 BOM) |

---

## เครื่องมือที่ต้องติดตั้ง (Prerequisites)

1. **Visual Studio 2026** (Toolset `v145`, รองรับไฟล์ `.slnx`) พร้อมติดตั้ง Component ดังนี้ใน Visual Studio Installer:
   - Workload: **Desktop development with C++**
   - Individual components:
     - **C++/CLI support for v145 build tools**
     - **.NET Framework 4.8 targeting pack**
     - **C++ Windows Forms Designer** (หากต้องการเปิดแก้ไขหน้าจอแบบลากวาง)
2. **OpenCV 4.8 ขึ้นไป หรือ OpenCV 5.1.0** (Windows Prebuilt `x64`):
   - แตกไฟล์ไว้ที่ **`C:\opencv`** (ให้มีโฟลเดอร์ `C:\opencv\build\include` และ `C:\opencv\build\x64\vc16`)
   - หรือหากติดตั้งไว้ที่ Path อื่น ให้ตั้งค่า Environment Variable ชื่อ **`OPENCV_DIR`** ชี้ไปยังโฟลเดอร์ `build` (เช่น `D:\libs\opencv\build`)

> **หมายเหตุเรื่องเวอร์ชัน OpenCV**: โปรเจกต์มีการ Auto-link ชื่อไฟล์ `opencv_world<version>.lib` และคัดลอก `.dll` ไปยังโฟลเดอร์ Output อัตโนมัติหลัง Build จึงใช้งานร่วมกันได้ทั้งเครื่องที่ลง OpenCV 4.8 / 4.10 และ OpenCV 5.1.0 โดยไม่ต้องแก้ `.vcxproj`

---

## วิธีเปิดและรันโปรเจกต์ใน Visual Studio 2026

1. Clone repository และเปิดไฟล์ **`UniformAccessGuard.slnx`** ด้วย Visual Studio 2026
2. ที่แถบด้านบน เลือก:
   - **Solution Configuration**: `Debug` หรือ `Release`
   - **Solution Platform**: **`x64`** *(จำเป็นต้องใช้ `x64` เท่านั้น เนื่องจาก OpenCV Windows build มีเฉพาะ 64-bit)*
3. กด **`Ctrl + Shift + B`** เพื่อ Build (ระบบจะคัดลอก OpenCV DLL ที่จำเป็นเข้า `x64\Debug` หรือ `x64\Release` ให้อัตโนมัติ)
4. กด **`F5`** เพื่อรันโปรแกรม — หน้าแรกคือ **Monitor (Form 1)** ซึ่งมีปุ่มเปิด **Form 2** และ **Form 3** ที่แถบขวา (ยังรันแยกได้ด้วย `--uniform-setup`, `--alert-log`, `--monitor`)

### การ Build และรันทดสอบอัตโนมัติผ่าน Command Line (PowerShell)

```powershell
# คอมไพล์ด้วย MSBuild ของ Visual Studio 2026
& "C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe" UniformAccessGuard.slnx /p:Configuration=Debug /p:Platform=x64 /m

# รันชุดทดสอบอัตโนมัติ 24 เคส (Form 2 HSV/YAML/ROI + Form 3 raiseAlert/CSV/Chart/Thai Path/Layout)
.\x64\Debug\UniformAccessGuard.exe --self-test | Out-String
```

---

## ฟีเจอร์ใน Form 1: Monitor (พร้อมใช้งาน)

- **แหล่งภาพ**: `ภาพนิ่ง` (รองรับ path ภาษาไทย), `วิดีโอ` (MP4/AVI/MOV/MKV — path ภาษาไทยแปลงเป็น 8.3 short path ให้อัตโนมัติ) และ `กล้อง…` (รองรับกล้อง USB / Virtual Camera หลายตัว พร้อมเลือกความละเอียด และกล้อง IP ผ่าน RTSP/HTTP MJPEG พร้อม Auto-Reconnect เมื่อสัญญาณหลุด) • ภาพนิ่งรัน YOLO ครั้งเดียวแล้วใช้กรอบเดิมซ้ำ
- **ตรวจจับคน**: `detectPeople()` ใช้ **YOLOv8n.onnx** ผ่าน `cv::dnn` (letterbox → 640×640, คลาส person, conf 0.40, NMS 0.45) • ไฟล์โมเดลอยู่ที่ `UniformAccessGuard/models/yolov8n.onnx` และถูกคัดลอกไปข้าง `.exe` อัตโนมัติตอน Build
- **วาดโซนด้วยเมาส์**: กด `วาดโซน` → คลิกซ้ายเพิ่มจุด (แปลงพิกัดด้วย `ImageUtils::toImagePoint()`) → คลิกขวาหรือกด `ปิดโซน` เพื่อปิดรูปหลายเหลี่ยม (ต้อง ≥ 3 จุด) • `Esc` = ยกเลิก • `inZone()` ใช้ `pointPolygonTest` กับจุดเท้า (กึ่งกลางขอบล่างของกรอบ)
- **ผลบนภาพ**: กรอบเทา = นอกโซน, เขียว = `Authorized`, แดง = `ALERT`, ส้ม = ยังไม่ได้ตั้งค่าเสื้ออ้างอิง • กรอบเส้นประ = บริเวณลำตัวที่นำไปตรวจสี
- **เชื่อมกับ Form 2/3**: เรียก `calcTorsoHist()` + `uniformScore()` เฉพาะคนในโซน แล้วเรียก `raiseAlert()` 1 ครั้งต่อเฟรม (ภาพหลักฐานมีกรอบผลวิเคราะห์) • โหลด `uniform_ref.yml` อัตโนมัติ • ถ้ายังไม่มีเสื้ออ้างอิงจะไม่แจ้งเตือนผิดพลาด
- **สถานะ**: คนทั้งหมด / คนในโซน / ใส่ถูก / ใส่ผิด, FPS + เวลา YOLO ต่อเฟรม, แถบสถานะด้านบนกะพริบแดงเมื่อเกิดการแจ้งเตือน
- **ทดสอบ**: `--self-test` มีเคส Form 1 (inZone, evaluatePeople, drawOverlay, MonitorForm) และทดสอบ YOLO จริงเมื่อวาง `selftest_people.jpg` ข้าง `.exe` • `--monitor-snapshot out.png [image.jpg]` บันทึกภาพหน้าจอ Form 1 เพื่อตรวจ UI

---

## ฟีเจอร์ใน Form 2: Uniform Setup (พร้อมใช้งาน)

- **แหล่งภาพ**:
  - `Load Image`: โหลดภาพ JPG / PNG / BMP / WEBP (รองรับชื่อไฟล์และโฟลเดอร์ภาษาไทยผ่าน `.NET File IO + cv::imdecode`)
  - `เปิดกล้อง` / `หยุดภาพ`: เปิดหน้าต่างเลือกกล้องกลาง (`CameraSelectForm`) เพื่อเลือกกล้อง USB / Virtual Camera หลายตัว หรือกล้อง IP (RTSP/HTTP) แชร์ค่าและโปรไฟล์ร่วมกับ Form 1 ผ่าน `camera_config.yml` (เข้ารหัสรหัสผ่านด้วย Windows DPAPI) และกดหยุดเฟรมนิ่งเพื่อลาก ROI ได้สะดวกโดยไม่ค้างหน้าจอ
- **การเลือก ROI ด้วยเมาส์**:
  - แปลงพิกัดเมาส์บน `PictureBox` (`SizeMode = Zoom`) กลับเป็นพิกัดภาพจริงโดยคิดขอบว่าง Letterbox ผ่าน `ImageUtils::toImagePoint()`
  - ตรวจสอบขนาดขั้นต่ำ **`20×20 px`** ตาม Flowchart
- **การวิเคราะห์สีและกราฟ H-S Histogram**:
  - แปลง `BGR → HSV` ใช้เฉพาะช่อง **H (30 bins)** และ **S (32 bins)** ตัดช่อง V ออกเพื่อลดผลกระทบจากความสว่าง
  - แสดงกราฟครบ 3 รูปแบบในแผงเดียว: **Hue Bar Chart (สีจริง 30 แท่ง)**, **Saturation Distribution + แถบค่าเฉลี่ย Mean S**, และ **2D H-S Heatmap** พร้อมกล่อง **Mean Color (RGB / HSV)**
- **การปรับ Threshold และโหมดทดสอบภาพอื่น**:
  - เลื่อน `TrackBar` ปรับ `Threshold` ได้ตั้งแต่ `0.00` – `1.00` (ค่าเริ่มต้น `0.60`)
  - ปุ่ม `Test Image...`: โหลดภาพทดสอบมาแสดงพร้อมประเมินบริเวณกลางภาพทันที และสามารถลาก ROI ใหม่บนภาพทดสอบได้โดยไม่ทับค่าอ้างอิงเดิม (มีปุ่ม `Back to Ref` สลับกลับ) พร้อมป้าย `PASS / FAIL` อัปเดตสดเมื่อเลื่อน `Threshold`
- **การบันทึกค่าอ้างอิง (`Save Reference`)**:
  - บันทึก `refHist` และ `threshold` ลงใน `AppState::get()` และเซฟไฟล์ **`uniform_ref.yml`** ข้างตัวโปรแกรมอัตโนมัติ (เมื่อเปิดฟอร์มใหม่จะโหลดค่าล่าสุดพร้อมสีเฉลี่ยจริงคืนให้ทันที)

---

## ฟีเจอร์ใน Form 3: Alert Log & Statistics (พร้อมใช้งาน)

- **ระบบแจ้งเตือน (`raiseAlert`)**:
  - ตรวจสอบผู้สวมชุดผิดเฉพาะคนที่อยู่ในโซน (`inZone == true && !uniformOk`) และนับเฟรมผิดติดกันครบ **`≥ 5 เฟรม`** (`AppState::get().alertFrames`) ก่อนแจ้งเตือนเพื่อกันกระพริบ พร้อม Cooldown 2 วินาที
  - ป้องกัน Data Race ด้วย `std::mutex` และมี API thread-safe (`AlertSystem::getEventsSnapshot()`, `getEventCount()`, `clearAllLogs()`, `getHistoryVersion()`) พร้อมรองรับการเรียกจาก Form 1
- **เสียงเตือนและภาพหลักฐาน**:
  - เล่นเสียงเตือนผ่าน `SystemSounds::Exclamation` หรือไฟล์ **`alert.wav`** ที่วางไว้ข้างตัวโปรแกรม (เปิด/ปิดได้จาก Checkbox `เปิดเสียงเตือน`)
  - บันทึกภาพหลักฐานพร้อมแถบ Timestamp, จำนวนคนในโซน และคะแนนความเหมือน ลงโฟลเดอร์ **`<ExeDir>\alerts\`** อัตโนมัติ (รองรับโฟลเดอร์และชื่อไฟล์ภาษาไทย)
- **ตารางบันทึก, สถิติ และกราฟตามเวลา**:
  - แสดงรายการแจ้งเตือนใน `DataGridView` (`#`, `เวลา`, `คนในโซน`, `คะแนน`, `สถานะ`) แบบเพิ่มแถวอัตโนมัติโดยไม่กระพริบ และคลิกแต่ละแถวเพื่อดูภาพหลักฐาน
  - แสดงสรุป **แจ้งเตือนวันนี้ / คนในโซนสูงสุด** และกราฟเส้นจำนวนคนในโซนตามเวลาพร้อมจุดสีแดงระบุช่วงที่เกิด Alert (อัปเดตสดอัตโนมัติทุก 500 ms แม้บันทึกเกิน 120 จุด)
- **ส่งออก CSV และเครื่องมือทดสอบ**:
  - `ส่งออก CSV`: สร้างไฟล์ CSV แบบ **UTF-8 BOM** เปิดภาษาไทยใน Microsoft Excel ได้ทันทีโดยไม่เพี้ยน
  - `ล้างบันทึก`, `จำลองแจ้งเตือน` (สำหรับทดสอบระบบแจ้งเตือน/เสียง/ภาพ/กราฟโดยไม่ต้องรอกล้อง) และ `ตั้งค่าเสื้อ (Form 2)` (เปิดแบบ single-instance ไม่ซ้อนกับหน้าต่างที่เปิดจาก Form 1)

---

## โครงสร้างไฟล์ (Project Structure)

```text
UniformAccessGuard/
├── UniformAccessGuard.slnx              # Solution สำหรับ Visual Studio 2026
├── UniformAccessGuard/
│   ├── UniformAccessGuard.vcxproj       # ตั้งค่า v145, C++17, OpenCV auto-path & DLL copy
│   ├── Main.cpp                         # จุดเริ่มต้นโปรแกรม (WinMain) และโหมด --self-test
│   ├── AppState.h / AppState.cpp        # ข้อมูลกลาง Singleton และ Auto-link OpenCV
│   ├── ImageUtils.h                     # MatToBitmap(), toImagePoint(), LoadImageUnicode()
│   ├── CameraManager.h / .cpp           # ตรวจจับกล้อง USB/Virtual (MF+DirectShow), IP/RTSP, DPAPI, camera_config.yml
│   ├── CameraSelectForm.h / .cpp        # หน้าต่างเลือกกล้องกลาง (USB / Virtual / IP Camera) ใช้ร่วมกันทั้ง Form 1 & 2
│   ├── UniformAnalysis.h / .cpp         # calcHsvHist(), calcTorsoHist(), uniformScore(), YAML I/O
│   ├── UniformSetupForm.h / .cpp        # Form 2: Uniform Setup (พร้อมใช้งาน)
│   ├── MonitorForm.h / .cpp             # Form 1: Monitor (งานคนที่ 1)
│   ├── MonitorVision.h / .cpp           # detectPeople() (YOLOv8n), inZone(), วาดกรอบ/โซนบนภาพ
│   ├── models/yolov8n.onnx              # โมเดลตรวจจับคน (คัดลอกข้าง .exe ตอน Build)
│   ├── AlertSystem.h / .cpp             # ระบบแจ้งเตือน raiseAlert(), ภาพหลักฐาน, กราฟ, CSV (งานคนที่ 3)
│   └── AlertLogForm.h / .cpp            # Form 3: Alert Log & Statistics (พร้อมใช้งาน)
└── README.md
```

---

## การเชื่อมต่อโค้ดร่วมกันของสมาชิกในทีม (`AppState.h` — เตรียมรับ Form 1)

Form 1 (`MonitorForm`) สามารถเรียกใช้ทั้งส่วนตรวจเสื้อของ **Form 2** และส่วนแจ้งเตือนของ **Form 3** ได้ทันทีผ่าน `#include "AppState.h"` และ `#include "ImageUtils.h"`:

```cpp
// 1. วนตรวจคนทุกคนในเฟรมปัจจุบัน แล้วเก็บผลลง results
std::vector<PersonResult> results;
for (const cv::Rect& personBox : detectPeople(frame)) {
    PersonResult pr;
    pr.box = personBox;
    pr.foot = cv::Point(personBox.x + personBox.width / 2, personBox.y + personBox.height);
    pr.inZone = inZone(pr.foot);
    if (pr.inZone) {
        cv::Mat torsoHist = calcTorsoHist(frame, personBox); // Form 2: ตัดลำตัว 25-75% กว้าง, 20-50% สูง
        pr.score = uniformScore(torsoHist);                  // Form 2: คะแนน 0.0 .. 1.0
        pr.uniformOk = (pr.score >= AppState::get().threshold);
    }
    results.push_back(pr);
}

// 2. เรียก raiseAlert() เพียง 1 ครั้งต่อเฟรม (ห้ามเรียกในลูปทีละคน)
//    ระบบ Form 3 จะนับเฟรมผิดติดกัน >= AppState::get().alertFrames (5 เฟรม),
//    บันทึกภาพหลักฐานลง <ExeDir>\alerts\, ส่งเสียงเตือน และอัปเดต Form 3 อัตโนมัติ
raiseAlert(frame, results);
```

### ข้อควรระวังสำคัญเมื่อ Merge Form 1 (`MonitorForm`)
1. **ห้ามนิยาม `MatToBitmap()` ซ้ำ**: `ImageUtils.h` นิยาม `MatToBitmap()` และ `ImageUtils::toImagePoint()` เป็น `inline` ไว้ให้ทุก Form ใช้ร่วมกันแล้ว ให้ `#include "ImageUtils.h"` ใน `MonitorForm.cpp` โดยตรงเพื่อป้องกัน `LNK2005`
2. **คงบรรทัด `AlertLogForm::EnsureAudioBridgeRegistered()` ใน `Main.cpp`**: เมื่อเปลี่ยนหน้าเริ่มต้นใน `Main.cpp` เป็น `MonitorForm` ให้คงการลงทะเบียน audio bridge ไว้ก่อน `Application::Run` เพื่อให้เสียง `SystemSounds` / `alert.wav` ทำงานตั้งแต่เปิดโปรแกรม (ส่วนโฟลเดอร์ภาพหลักฐาน `AlertSystem` จะชี้ไปที่ `<ExeDir>\alerts` อัตโนมัติ)
3. **ห้าม `#include <opencv2/...>` ลงในไฟล์ `.h` ของ Form** (`MonitorForm.h`, `UniformSetupForm.h`, `AlertLogForm.h`) ให้ใช้ Forward Declaration (`struct ...Native;`) และ include OpenCV เฉพาะใน `.cpp` และบันทึกไฟล์ `.h` ที่มีภาษาไทยเป็น **UTF-8 with BOM** เพื่อให้ **Windows Forms Designer** เปิดแก้ไขหน้าจอได้ปกติ
4. **ห้ามตั้ง `<EntryPointSymbol>main</EntryPointSymbol>`** ใน `.vcxproj` เพราะจะข้ามขั้นตอนเริ่มต้น Native CRT/TLS ของ C++/CLI ให้ใช้ `WinMain` คู่กับ `<CLRThreadAttribute>STAThreadingAttribute</CLRThreadAttribute>` ตามที่ตั้งค่าไว้แล้ว
5. **การทำงานร่วมกันบน Git**: แตก branch ส่วนตัวจาก `main` (เช่น `feature/monitor`) แล้วค่อย Merge กลับเข้า `main` เมื่อคอมไพล์ `Debug|x64` และรัน `--self-test` ผ่านครบทั้งหมด
