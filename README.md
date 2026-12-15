# Uniform Access Guard

ระบบควบคุมการเข้าพื้นที่หวงห้ามด้วยการตรวจจับคนและตรวจสอบเสื้อยูนิฟอร์มอัตโนมัติ  
พัฒนาด้วย **C++/CLI Windows Forms (.NET Framework 4.8)** ร่วมกับ **OpenCV** บน **Visual Studio 2026**

---

## ภาพรวมระบบ (Overview)

โปรแกรมแบ่งการทำงานออกเป็น 3 หน้าจอ (Windows Forms) ที่แชร์ข้อมูลผ่านคลาสกลาง `AppState` (Native C++ Singleton):

| Form | ไฟล์หลัก | ผู้รับผิดชอบ | สถานะ | รายละเอียด |
| :--- | :--- | :---: | :---: | :--- |
| **Form 1: Monitor** | `MonitorForm.h / .cpp` | คนที่ 1 | โครงเริ่มต้น | เปิดภาพ/วิดีโอ/Webcam, ตรวจจับคน (YOLOv8n), วาดโซนหวงห้าม (`inZone`) |
| **Form 2: Uniform Setup** | `UniformSetupForm.h / .cpp`<br>`UniformAnalysis.h / .cpp` | คนที่ 2 | พร้อมใช้งาน | โหลดภาพ/ถ่ายจากกล้อง, ลาก ROI เสื้อตัวอย่าง, วิเคราะห์ 2D H-S Histogram, ปรับ Threshold, ทดสอบกับภาพอื่น และบันทึกอ้างอิง |
| **Form 3: Alert Log** | `AlertLogForm.h / .cpp` | คนที่ 3 | โครงเริ่มต้น | แจ้งเตือนเมื่อผิดติดกัน ≥ 5 เฟรม, บันทึกภาพหลักฐาน, แสดงสถิติ และส่งออก CSV |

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
4. กด **`F5`** เพื่อรันโปรแกรม (ปัจจุบัน `Main.cpp` ตั้งค่าเปิดหน้าจอ **Uniform Setup** โดยตรงสำหรับทดสอบส่วนงาน Form 2)

### การ Build และรันทดสอบอัตโนมัติผ่าน Command Line (PowerShell)

```powershell
# คอมไพล์ด้วย MSBuild ของ Visual Studio 2026
& "C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe" UniformAccessGuard.slnx /p:Configuration=Debug /p:Platform=x64 /m

# รันชุดทดสอบอัตโนมัติ 12 เคส (ตรวจสอบ HSV Histogram, Torso Crop, Letterbox, YAML, STA และ Form)
.\x64\Debug\UniformAccessGuard.exe --self-test
```

---

## ฟีเจอร์ใน Form 2: Uniform Setup (พร้อมใช้งาน)

- **แหล่งภาพ**:
  - `Load Image`: โหลดภาพ JPG / PNG / BMP / WEBP (รองรับชื่อไฟล์และโฟลเดอร์ภาษาไทยผ่าน `.NET File IO + cv::imdecode`)
  - `Capture Camera` / `Freeze Frame`: เปิดกล้อง Webcam สดและกดหยุดเฟรมนิ่งเพื่อลาก ROI ได้สะดวก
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
  - บันทึก `refHist` และ `threshold` ลงใน `AppState::get()` และเซฟไฟล์ **`uniform_ref.yml`** ข้างตัวโปรแกรมอัตโนมัติ (เมื่อเปิดฟอร์มใหม่จะโหลดค่าล่าสุดคืนให้ทันที)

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
│   ├── UniformAnalysis.h / .cpp         # calcHsvHist(), calcTorsoHist(), uniformScore(), YAML I/O
│   ├── UniformSetupForm.h / .cpp        # Form 2: Uniform Setup (พร้อมใช้งาน)
│   ├── MonitorForm.h / .cpp             # Form 1: Monitor (งานคนที่ 1)
│   └── AlertLogForm.h / .cpp            # Form 3: Alert Log (งานคนที่ 3)
└── README.md
```

---

## การเชื่อมต่อโค้ดร่วมกันของสมาชิกในทีม (`AppState.h`)

Form 1 สามารถเรียกใช้ฟังก์ชันตรวจเสื้อของ Form 2 ได้ทันทีผ่าน `#include "AppState.h"`:

```cpp
cv::Mat torsoHist = calcTorsoHist(frame, personBox);   // ตัดลำตัว 25-75% กว้าง, 20-50% สูง
double score      = uniformScore(torsoHist);           // เทียบกับ AppState::get().refHist (0.0 .. 1.0)
bool uniformOk    = (score >= AppState::get().threshold);
```

### ข้อควรระวังสำหรับทีม (Visual Studio 2026 C++/CLI)
1. **ห้าม `#include <opencv2/...>` ลงในไฟล์ `.h` ของ Form** (`MonitorForm.h`, `UniformSetupForm.h`, `AlertLogForm.h`) ให้ใช้ Forward Declaration (`struct ...Native;`) และ include OpenCV เฉพาะใน `.cpp` เพื่อให้ **Windows Forms Designer** เปิดแก้ไขหน้าจอได้ปกติ
2. **ห้ามตั้ง `<EntryPointSymbol>main</EntryPointSymbol>`** ใน `.vcxproj` เพราะจะข้ามขั้นตอนเริ่มต้น Native CRT/TLS ของ C++/CLI ให้ใช้ `WinMain` คู่กับ `<CLRThreadAttribute>STAThreadingAttribute</CLRThreadAttribute>` ตามที่ตั้งค่าไว้แล้ว
3. **การทำงานร่วมกันบน Git**: แตก branch ส่วนตัวจาก `main` (เช่น `feature/monitor`, `feature/alert-log`) แล้วค่อย Merge กลับเข้า `main` เมื่อคอมไพล์ `Debug|x64` ผ่าน
