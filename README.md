# Uniform Access Guard

ระบบควบคุมการเข้าพื้นที่หวงห้ามด้วยการตรวจจับคนและตรวจสอบเสื้อยูนิฟอร์มอัตโนมัติ  
พัฒนาด้วย **C++/CLI Windows Forms (.NET Framework 4.8)** ร่วมกับ **OpenCV** บน **Visual Studio 2026**

---

## ภาพรวมระบบ (Overview)

โปรแกรมแบ่งการทำงานออกเป็น 3 หน้าจอ (Windows Forms) ที่แชร์ข้อมูลผ่านคลาสกลาง `AppState` (Native C++ Singleton):

| Form | ไฟล์หลัก | ผู้รับผิดชอบ | สถานะ | รายละเอียด |
| :--- | :--- | :---: | :---: | :--- |
| **Form 1: Monitor** | `MonitorForm.h / .cpp`<br>`MonitorVision.h / .cpp`<br>`ShirtFeatures.h / .cpp` | คนที่ 1 | พร้อมใช้งาน | เลือก Webcam (USB / กล้องในตัว / OBS Virtual Camera), ตรวจจับคน + รูปร่างคน (YOLOv8n-seg) + ไหล่/สะโพก (YOLOv8n-pose), โซนหวงห้ามแบบ "แตะนิดเดียวก็นับ", ตรวจสีเสื้อแบบทนแสง + ตรา/ลวดลาย, ติดตามคน (#id), `raiseAlert()` |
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
4. เลือก Configuration เป็น **Release** (Debug ช้ากว่าหลายเท่า — Release บนโน้ตบุ๊ก ROG Strix G614JI: ภาพ ~30 FPS, YOLOv8n-seg + pose ~50 ms ≈ 15 ครั้ง/วินาที) แล้วกด **`F5`** เพื่อรันโปรแกรม — หน้าแรกคือ **Monitor (Form 1)** ซึ่งมีปุ่มเปิด **Form 2** และ **Form 3** ที่แถบขวา (ยังรันแยกได้ด้วย `--uniform-setup`, `--alert-log`, `--monitor`)

### การ Build และรันทดสอบอัตโนมัติผ่าน Command Line (PowerShell)

```powershell
# คอมไพล์ด้วย MSBuild ของ Visual Studio 2026
& "C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe" UniformAccessGuard.slnx /p:Configuration=Debug /p:Platform=x64 /m

# รันชุดทดสอบอัตโนมัติ 59 เคส (Form 1 โซน/รูปร่างคน/กรอบเสื้อ/สีทนแสง/ตรา/tracking/กล้องหลุด + Form 2 + Form 3)
# ต้องวาง selftest_people.jpg ข้าง .exe เพื่อทดสอบโมเดลกับภาพจริง (ไม่มีจะขึ้น [SKIP])
.\x64\Debug\UniformAccessGuard.exe --self-test | Out-String
```

---

## ฟีเจอร์ใน Form 1: Monitor (พร้อมใช้งาน)

- **กล้อง (Webcam เท่านั้น)**: เลือกกล้องจากรายการในการ์ด `01 · CAMERA` ได้ทันที — แต่ละตัวมีป้ายบอกชนิด `กล้องในตัว (Laptop)` / `USB Webcam` / `กล้องเสมือน (OBS ฯลฯ)` (แยกด้วยค่า `InLocalMachineContainer` ของ Windows และชื่อไดรเวอร์) • กด `รีเฟรช` หลังเสียบกล้องใหม่ หรือหลังเปิด OBS Virtual Camera • เปิดกล้องแบบ async (หน้าจอไม่ค้าง) • เปลี่ยนกล้องระหว่างตรวจได้เลย • โปรแกรมจำกล้องล่าสุดไว้ใน `camera_config.yml` (ใช้ร่วมกับ Form 2) • กด `หยุด` แล้วจะปล่อยกล้องคืนให้ Form 2 หรือโปรแกรมอื่นใช้
- **รูปร่างคนจาก YOLOv8n-seg**: ใช้ `models/yolov8n-seg.onnx` (copy ข้าง .exe อัตโนมัติตอน build) ซึ่งให้ทั้งกรอบคนและ mask รูปร่างคนในรอบเดียว • ถ้าไม่มีไฟล์นี้จะกลับไปใช้ `yolov8n.onnx` (กรอบอย่างเดียว) • ป้ายในการ์ดสถานะบอกว่าใช้โมเดลไหน
- **กรอบเสื้อ (เส้นประ) จากไหล่–สะโพก**: `models/yolov8n-pose.onnx` (อินพุต 320 px) หาไหล่และสะโพกของแต่ละคน → กรอบเสื้ออยู่ระหว่างไหล่ทั้งสองข้าง จากใต้แนวไหล่ถึงเหนือสะโพก (ถ้าไม่เห็นสะโพก เช่นนั่งใกล้กล้อง ใช้ลงไป 1 ช่วงไหล่) • ไม่เจอไหล่ → ใช้จุดที่ลึกที่สุดในรูปร่างคน (กลางลำตัว) → ไม่มี mask ใช้สัดส่วนกรอบคนแบบเดิม • คนอยู่ใกล้กล้องแต่ไม่เห็นไหล่ (ก้มหน้าเข้ากล้อง) แสดง `SHIRT NOT VISIBLE` และไม่ตัดสินว่าใส่ผิด • กรอบเส้นประและคะแนนบนจอถูกเฉลี่ยต่อคน (#id) จึงนิ่งขึ้น (สั่นจาก 6.2 → 3.4 px ใน self-test)
- **โซนหวงห้าม: แตะนิดเดียวก็นับ**: คนจะถือว่า "อยู่ในโซน" ทันทีที่ส่วนใดของร่างกาย (มือ แขน เท้า ฯลฯ) แตะโซนแม้ 1 พิกเซล (ขอบโซนนับด้วย) • ถ้าไม่มี mask ใช้กรอบคนแตะโซนแทน • `MonitorVision::touchesZone()`
- **สีเสื้อทนแสง (Lab)**: ตอนกด บันทึก ใน Form 2 จะเก็บ "ลายเซ็นสี" ลง `uniform_features.yml` — มุมสี (hue angle) ของพิกเซลที่มีสีใน Lab + สัดส่วนพิกเซลสี + ความสว่างกลาง (เทียบแบบ log ยอมให้ต่างได้มาก) แทน H-S histogram ที่แกว่งมากกับเสื้อดำ/ขาว/เทา (ทดสอบกับเสื้อดำจริง: วิธีเดิม 0.54–0.69 แกว่งรอบเกณฑ์, วิธีใหม่ 0.93–0.95) • วัดเฉพาะพิกเซลที่เป็นตัวคน (ไม่รวมผนัง) และกรอบเสื้อเลื่อนตามกลางลำตัว (ยกแขนแล้วกรอบไม่หลุดไปที่ผนัง) • self-test: เสื้อตัวเดิมในแสง 0.55×–1.6× / แสงอุ่น / แสงเย็น ได้ ≥ 0.84, เสื้อสีอื่น ≤ 0.14 (เกณฑ์ 0.60) • ข้อจำกัด: ขาว↔เทา และ กรมท่า↔ฟ้า แยกไม่ได้เมื่อแสงเปลี่ยนมาก • ถ้ายังไม่มี `uniform_features.yml` (บันทึกจากเวอร์ชันเก่า) ระบบสร้างลายเซ็นสีจาก `meanBgr` ใน `uniform_ref.yml` ให้อัตโนมัติ ไม่ต้องบันทึกใหม่ (แต่การตรวจตรา/ลวดลายยังต้องบันทึกใน Form 2)
- **กล้องหลุดแล้วต่อเองอัตโนมัติ**: ถ้าสาย USB หลุด / Windows พักกล้อง / ไดรเวอร์สะดุด ระบบจะขึ้น "สัญญาณกล้องขาด — กำลังเชื่อมต่อใหม่อัตโนมัติ (ครั้งที่ n)" แล้วลองเปิดกล้องตัวเดิมใหม่ทุก 2–5 วินาที (ค้นหาจาก device path จึงเจอแม้ Windows เปลี่ยนลำดับกล้อง) เสียบกลับแล้วตรวจต่อได้เลย • เปลี่ยนไปกล้องที่ความละเอียดต่างกัน โซนจะถูกปรับสัดส่วนตามภาพใหม่ให้อัตโนมัติ
- **ทนไฟล์เสีย / โฟลเดอร์ชื่อไทย**: `zone.txt`, `view_flip.txt`, `uniform_ref.yml`, `uniform_features.yml`, `camera_config.yml` ที่เสียหรือถูกแก้มือจะถูกข้ามอย่างปลอดภัย (โปรแกรมไม่ค้าง) • บันทึก/โหลดเสื้ออ้างอิงได้แม้วางโปรแกรมในโฟลเดอร์ชื่อภาษาไทย
- **ติดตามคน (Tracking)**: `MonitorVision::PersonTracker` จับคู่กรอบคนข้ามเฟรมด้วย IoU (≥ 0.3) ให้แต่ละคนมีหมายเลขคงที่ (`#1 ALERT 0.31`) • ผลใส่ถูก/ผิดของแต่ละคนใช้เสียงข้างมากจาก 5 detection ล่าสุด จึงไม่กระพริบเพราะเฟรมเดียว • นับ `เข้าโซนแล้ว n คน` แบบไม่นับคนเดิมซ้ำ (แสดงในการ์ดโซน)
- **ภาพหลักฐานไม่เห็นหน้า (PDPA)**: ภาพที่ `raiseAlert()` บันทึกลงโฟลเดอร์ `alerts` จะถูกทำโมเสกบริเวณศีรษะ (จากขอบบนของกรอบคนถึงบริเวณลำตัว) ส่วนเสื้อ ป้าย และเวลายังอ่านได้ • จอ Monitor ของเจ้าหน้าที่ยังเห็นภาพปกติ
- **กลับภาพ (Flip)**: ปุ่ม `↔ กลับซ้าย-ขวา` และ `↕ กลับบน-ล่าง` (เปิดได้พร้อมกัน) — กลับภาพตั้งแต่ตอนอ่านจากกล้อง ก่อนเข้า YOLO จึงตรวจจับตรงกับภาพที่เห็น • โซนที่วาดไว้จะกลับตามให้อัตโนมัติ • ใช้ร่วมกับกล้องใน Form 2 (ตราบนเสื้อจะได้ไม่กลับด้านเวลาเทียบ) • จำค่าไว้ใน `view_flip.txt`
- **ตรวจจับคน**: `MonitorVision::detectPeopleWithMasks()` ผ่าน `cv::dnn` (letterbox → 640×640, คลาส person, conf 0.40, NMS 0.45) — ใช้ `yolov8n-seg.onnx` ถ้ามี (กรอบ + mask) ไม่งั้นใช้ `yolov8n.onnx` (กรอบอย่างเดียว) • `yolov8n-pose.onnx` (320×320) รันต่อเพื่อหาไหล่/สะโพก • โมเดลทั้ง 3 ไฟล์อยู่ใน `UniformAccessGuard/models/` และถูกคัดลอกไปข้าง `.exe` อัตโนมัติตอน Build • `detectPeople()` (API กลางใน `AppState.h`) ยังใช้ได้เหมือนเดิม
- **วาดโซนด้วยเมาส์**: กด `วาดโซน` → คลิกซ้ายเพิ่มจุด (แปลงพิกัดด้วย `ImageUtils::toImagePoint()`) → คลิกขวาหรือกด `ปิดโซน` เพื่อปิดรูปหลายเหลี่ยม (ต้อง ≥ 3 จุด) • `Esc` = ยกเลิก • Form 1 ตัดสิน "อยู่ในโซน" ด้วย `touchesZone()` (ส่วนใดของร่างกายแตะโซน) — `inZone(foot)` แบบจุดเท้ายังมีไว้ให้โค้ดอื่นเรียกได้ • โซนถูกบันทึกใน `zone.txt` ข้าง `.exe` (พิกัดแบบสัดส่วน 0–1) และโหลดกลับอัตโนมัติเมื่อเปิดโปรแกรมครั้งถัดไป แม้เปลี่ยนความละเอียดกล้อง
- **ผลบนภาพ**: ในโซน — เขียว = `Authorized`, แดง = `ALERT` • นอกโซน — เขียว = `OUT OK`, ส้มเข้ม = `OUT WRONG` (ตรวจเสื้อแต่ไม่แจ้งเตือน) • เหลือง = ยังไม่ได้ตั้งค่าเสื้ออ้างอิง หรือ `SHIRT NOT VISIBLE` • เส้นบางรอบตัว = รูปร่างคนที่ใช้ตรวจโซน • กรอบเส้นประ = บริเวณเสื้อที่นำไปตรวจสี/ตรา
- **เชื่อมกับ Form 2/3**: `MonitorVision::evaluatePeople()` ตรวจเสื้อ **ทุกคนในภาพ** (ทั้งในและนอกโซน) ด้วยลายเซ็นสี Lab (หรือ `calcTorsoHist()` + `uniformScore()` ของ Form 2 เมื่อไม่มีลายเซ็นสี) แล้วเรียก `raiseAlert()` ซึ่งแจ้งเตือนเฉพาะคนในโซน 1 ครั้งต่อเฟรม (ภาพหลักฐานมีกรอบผลวิเคราะห์) • โหลด `uniform_ref.yml` อัตโนมัติ • ถ้ายังไม่มีเสื้ออ้างอิงจะไม่แจ้งเตือนผิดพลาด
- **สถานะ**: คนทั้งหมด / คนในโซน / ใส่ถูก / ใส่ผิด (นับทั้งภาพ) + บรรทัดแยก `ใส่ผิด — ในโซน n · นอกโซน n`, FPS + อัตรา YOLO (Release build บน ROG Strix G614JI: ภาพ ~30 FPS, YOLO seg + pose ~15 ครั้ง/วินาที ~50 ms) • แถบสถานะบอก “พบชุดไม่ถูกต้องนอกโซน” แยกจากการแจ้งเตือนในโซน, แถบสถานะด้านบนกะพริบแดงเมื่อเกิดการแจ้งเตือน
- **ทดสอบ**: `--self-test` มีเคส Form 1 (แตะโซน, mask/pose บนภาพจริง, กรอบเสื้อจากไหล่/รูปร่าง, เสื้อไม่เห็น, สีทนแสง, กรอบนิ่ง, tracking, PDPA, flip, กล้องหลุด, ไฟล์เสีย, path ไทย, ป้ายชนิดกล้อง, drawOverlay, MonitorForm) • `--bench-camera [วินาที ≤ 600]` วัด FPS กับ Webcam จริง • `--colour-live-check` ปรับ exposure กล้องจากมืดไปสว่างแล้วพิมพ์คะแนนสีวิธีเดิมเทียบวิธีใหม่ (ต้องมีคนอยู่หน้ากล้อง) • `--monitor-snapshot out.png [image.jpg]` บันทึกภาพหน้าจอ Form 1 เพื่อตรวจ UI

---

## จุดเด่นบนเสื้อ: ตรา / ข้อความ / ลวดลาย (`ShirtFeatures.h / .cpp`)

นอกจากสีเสื้อ ระบบตรวจ “จุดเด่น” ของเสื้ออ้างอิงอีก 2 ชั้น โดยใช้ OpenCV ที่มีอยู่แล้ว (ไม่ต้องติดตั้งเพิ่ม):

| ชั้น | วิธี | ใช้แยกอะไร |
|---|---|---|
| สีเสื้อ (ทนแสง) | Lab: มุมสีของพิกเซลที่มีสี (16 bins, นับเป็นสีเมื่อ chroma ≥ 8 และ ≥ 0.15×(L+50)) + สัดส่วนพิกเซลสี + ความสว่างกลาง (log, σ 0.6) วัดเฉพาะพิกเซลตัวคน | สีเสื้อต่างกัน, ดำ vs ขาว • ทนแสงมืด/สว่าง 0.55×–1.6× และแสงอุ่น/เย็น |
| ตรา / โลโก้ / ข้อความที่พิมพ์ | ORB keypoints (800 จุด) → BFMatcher + ratio test 0.8 → RANSAC homography (ต้อง ≥ 15 inliers และ ≥ 45% ของคู่ที่ผ่าน ratio test + รูปทรงที่ project ต้องนูนและขนาดสมเหตุสมผล) | เสื้อสีเดียวกันแต่ตราต่างกัน / ไม่มีตรา • ทนต่อการหมุน ย่อ-ขยาย ~2 เท่า และแสงต่างกัน |
| ลวดลายผ้า | Uniform LBP 59 bins × 4 ช่อง (2×2 เก็บทิศของลาย) → Bhattacharyya (ผ่านเมื่อ ≥ 0.57) | เสื้อเรียบ vs ลายทาง vs ลายตาราง ที่สีคล้ายกัน |

- **ตั้งค่าใน Form 2**: ลาก ROI บนเสื้อ (ครอบตรา/ข้อความด้วย) → จุดสีทองบนภาพ = จุดเด่นที่จับได้ • แถบ `04 · FEATURES` บอกจำนวนจุดเด่น หรือ “เสื้อเรียบ” (< 30 จุด ระบบข้ามการตรวจตราให้อัตโนมัติ) • ติ๊ก `ต้องพบตรา/ข้อความเดียวกัน` (ค่าเริ่มต้น) และ/หรือ `ต้องมีลวดลายผ้าเหมือนกัน` • โหมดทดสอบภาพแสดงผล `ตรา: ตรงกัน n จุด · ลวดลาย 0.xx` และวาดกรอบสีขาวรอบตราที่พบ
- **บันทึก**: กด `บันทึกเป็นเสื้ออ้างอิง` จะเขียน `uniform_features.yml` ข้าง `uniform_ref.yml` (รองรับ path ภาษาไทย) • Form 1 โหลดอัตโนมัติ
- **ใน Monitor**: ป้ายบนกรอบคนต่อท้าย `+LOGO` / `-LOGO` และวาดกรอบตราที่พบ • คนที่สีเสื้อตรงแต่ไม่พบตรา (เมื่อเปิดกฎ) จะถูกนับเป็นใส่ผิด
- **ข้อจำกัด**: ตราต้องใหญ่พอในภาพ — ถ้าลำตัวกว้างน้อยกว่า 48 px (อยู่ไกลกล้อง) ระบบจะไม่ตัดสินจากตรา (ใช้สีและลวดลายแทน) เพื่อไม่ให้แจ้งเตือนผิด • ตรวจ “ข้อความ” แบบเทียบรูปแบบตัวอักษรที่พิมพ์ ไม่ได้อ่านเป็นตัวอักษร (ไม่ใช่ OCR)
- **ทดสอบ**: `--self-test` (ตราเดียวกันใกล้/ไกล/หมุน/มืด ✓, ตราอื่น ✗, เสื้อเรียบ ✗, ลวดลาย, save/load path ไทย, Monitor end-to-end) • `--features-live-check out.png` ทดสอบกับ Webcam จริง: สร้างอ้างอิงจากเฟรมแรก แล้วตรวจเฟรมถัดไปหลัง 1.5 วินาที

---

## ฟีเจอร์ใน Form 2: Uniform Setup (พร้อมใช้งาน)

- **แหล่งภาพ**:
  - `Load Image`: โหลดภาพ JPG / PNG / BMP / WEBP (รองรับชื่อไฟล์และโฟลเดอร์ภาษาไทยผ่าน `.NET File IO + cv::imdecode`)
  - `เปิดกล้อง` / `หยุดภาพ`: เปิดหน้าต่างเลือกกล้องกลาง (`CameraSelectForm`) เพื่อเลือก Webcam (USB / กล้องในตัว / OBS Virtual Camera พร้อมป้ายชนิด) แชร์กล้องล่าสุดร่วมกับ Form 1 ผ่าน `camera_config.yml` (โหมดกล้อง IP ถูกซ่อนในเวอร์ชัน Webcam-only แต่โค้ดยังอยู่ใน `CameraManager`) และกดหยุดเฟรมนิ่งเพื่อลาก ROI ได้สะดวกโดยไม่ค้างหน้าจอ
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
│   ├── MonitorVision.h / .cpp           # ตรวจจับคน + mask + pose, touchesZone(), กรอบเสื้อ, tracker, PDPA, pipeline กล้อง, วาดผลบนภาพ
│   ├── ShirtFeatures.h / .cpp           # สีเสื้อทนแสง (Lab), ตรา/ข้อความ (ORB + homography), ลวดลาย (LBP)
│   ├── models/yolov8n-seg.onnx          # ตรวจจับคน + รูปร่างคน (โมเดลหลัก)
│   ├── models/yolov8n-pose.onnx         # ไหล่/สะโพก สำหรับกรอบเสื้อ (อินพุต 320)
│   ├── models/yolov8n.onnx              # สำรอง: ตรวจจับคนอย่างเดียว (ทุกโมเดลคัดลอกข้าง .exe ตอน Build)
│   ├── AlertSystem.h / .cpp             # ระบบแจ้งเตือน raiseAlert(), ภาพหลักฐาน, กราฟ, CSV (งานคนที่ 3)
│   └── AlertLogForm.h / .cpp            # Form 3: Alert Log & Statistics (พร้อมใช้งาน)
└── README.md
```

---

## การเชื่อมต่อโค้ดร่วมกันของสมาชิกในทีม (`AppState.h` — เตรียมรับ Form 1)

Form 1 (`MonitorForm`) สามารถเรียกใช้ทั้งส่วนตรวจเสื้อของ **Form 2** และส่วนแจ้งเตือนของ **Form 3** ได้ทันทีผ่าน `#include "AppState.h"` และ `#include "ImageUtils.h"`:

```cpp
// API กลางแบบเดิม (ยังใช้ได้) — Form 1 จริงใช้ MonitorVision::evaluatePeople() ซึ่งเพิ่ม mask, กรอบเสื้อจาก pose,
// สีทนแสง และกฎ "แตะโซน" ให้ครบ และเติมฟิลด์ใหม่ใน PersonResult (silhouette, torsoRect, shirtVisible, trackId ...)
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

---

## เครดิตโมเดล

`yolov8n.onnx`, `yolov8n-seg.onnx`, `yolov8n-pose.onnx` คือโมเดลทางการของ [Ultralytics YOLOv8](https://github.com/ultralytics/ultralytics) (ลิขสิทธิ์ AGPL-3.0) แปลงเป็น ONNX (opset 12) เพื่อใช้กับ `cv::dnn`
