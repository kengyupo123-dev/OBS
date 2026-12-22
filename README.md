# OBS Camera Switcher (Native C/C++ Plugin for OBS Studio)

ปลั๊กอิน **Camera Switcher** แบบ Native C/C++ (`.dll`) สำหรับ **OBS Studio 30+ / 31+** บน Windows พร้อมหน้าต่าง **Custom Dock** สไตล์วิดีโอสวิตเชอร์ออกอากาศ (ATEM-inspired)

A native C/C++ OBS Studio plugin (`.dll`) providing an ATEM-inspired **Camera Switcher** custom dock with Preview/Program (PVW/PGM) buses, `CUT` and `AUTO` transitions, and support for both **Scene Mode** and **Source Mode**.

---

## Features / ความสามารถหลัก

- **Live Video Preview (`obs_display_t`)**: จอแสดงภาพสดแบบเรียลไทม์ รองรับโหมด **PVW + PGM** (2 จอคู่ Preview/Program), **Multiview** (ตารางจอสดทุกกล้อง คลิกเดียวเลือก PVW / ดับเบิลคลิกตัดขึ้น PGM ทันที), และ **Off** (ปิดจอเพื่อไม่กิน GPU)
- **Program (PGM) & Preview (PVW) Buses**: แถบปุ่มกล้องพร้อมไฟ Tally สีแดง (On-Air / PGM) และสีเขียว (Queued / PVW)
- **CUT, AUTO & T-Bar Fader**: ปุ่มตัดภาพทันที (`CUT`), ปุ่มสลับภาพพร้อมเอฟเฟกต์ (`AUTO`) ที่เลือกชนิด Transition และตั้งเวลา (ms) ได้, และ **T-Bar (Manual Transition Fader)** สำหรับลากสลับภาพด้วยมือ (ใน Scene Mode + Studio Mode จะควบคุม OBS T-Bar แบบสด `0–1023` ส่วนโหมดอื่นจะสั่ง AUTO เมื่อลากสุดปลายทาง)
- **DSK / Overlays Quick Toggle**: แถบปุ่มเปิด/ปิดกราฟิกทับภาพ (Logo, Lower Third, Bug) แบบรวดเร็วพร้อมไฟสถานะสีส้ม (`ON`) และปุ่ม `CLEAR ALL` ปิดทุก Overlay ในคลิกเดียว
- **Title Bar (VDO)**: เลือกไฟล์วิดีโอในเครื่อง (`.mp4`, `.webm`, `.mov`, `.mkv`, `.avi`, `.gif`) มาเล่นทับบนจอ OBS ได้ทันที รองรับทั้งโหมด **Play Once & Auto-Hide** (จบแล้วซ่อนอัตโนมัติ) และ **Loop**, เลือกตำแหน่ง **Lower Third / Fullscreen / Top Bar**, พร้อมใส่ข้อความพาดหัว (**Title Text**) ทับบนวิดีโอได้ (รองรับภาษาไทยและอังกฤษ UTF-8)
- **Scene Mode**: ผูกแต่ละปุ่มกล้องเข้ากับ OBS Scene รองรับ Studio Mode และซิงก์สถานะกับ OBS อัตโนมัติ
- **Source Mode**: สลับเปิด/ปิดกล้องหลายตัวภายใน Scene เดียวแบบ Atomic (เปิดกล้องเป้าหมายและซ่อนกล้องอื่นในกลุ่มพร้อมกัน) รองรับ Show/Hide Transition และ Software Preview
- **Settings Dialog & Auto-Save**: เพิ่ม/ลบ/เรียงลำดับช่องกล้อง ตั้งชื่อ สีปุ่ม และบันทึกค่าลง `config.json` อัตโนมัติ

---

## Project Structure / โครงสร้างโปรเจกต์

```text
obs-camera-switcher/
├── CMakeLists.txt                  # Build config (obs-camera-switcher.dll + switcher-unit-tests)
├── CMakePresets.json               # VS 2022 / Ninja / Unit-Tests-Only presets
├── buildspec.json                  # OBS 31.0.1 dependency metadata
├── data/
│   └── locale/
│       └── en-US.ini               # Localization strings
├── src/
│   ├── plugin-main.cpp             # OBS module entry point & dock registration
│   ├── plugin-support.h/.c         # OBS logging & version helpers
│   ├── switcher-types.hpp          # Shared POD data structures (no OBS/Qt deps)
│   ├── switcher-state-machine.hpp/.cpp  # Pure C++17 switching state machine
│   ├── switcher-controller.hpp/.cpp     # OBS frontend API & Qt thread-safe bridge
│   ├── obs-preview-widget.hpp/.cpp      # Native obs_display_t live video preview widget
│   ├── switcher-dock.hpp/.cpp           # Qt6 Custom Dock UI (Previews/PGM/PVW/CUT/AUTO/T-Bar/DSK/Title Bar VDO)
│   └── settings-dialog.hpp/.cpp         # Qt6 Tabbed Settings Dialog (Cameras, DSK/Overlays & Title Bar VDO)
└── tests/
    └── test_switcher_state_machine.cpp  # Standalone C++17 unit tests
```

---

## Prerequisites / สิ่งที่ต้องติดตั้งก่อน Build (Windows x64)

1. **Visual Studio 2022** (Community Edition ใช้งานฟรี) พร้อม Workload:
   - **Desktop development with C++** (MSVC v143 x64 build tools + Windows 10/11 SDK)
2. **CMake 3.24+** (ติดตั้งแยกหรือใช้ CMake ที่มากับ Visual Studio 2022)
3. **OBS Studio 30+ / 31+ SDK & Qt6** (สำหรับ Build ไฟล์ `.dll` — ไม่จำเป็นหากรันแค่ Unit Tests):
   - ดาวน์โหลด `obs-deps` (x64), `obs-deps-qt6` (x64), และ `obs-studio` headers/libs (เวอร์ชันตรงกับ `buildspec.json` เช่น OBS 31.0.1) แล้วแตกไฟล์ไว้ในโฟลเดอร์ `.deps/`:
     - `.deps/obs-deps-x64`
     - `.deps/obs-deps-qt6-x64`
     - `.deps/obs-studio-x64`
   - หรือระบุ path ของ SDK ผ่าน `-DCMAKE_PREFIX_PATH="C:/path/to/obs-studio;C:/path/to/qt6;C:/path/to/obs-deps"`

---

## Build Instructions / วิธี Build

### 1. Build & Run Standalone Unit Tests (ไม่ต้องใช้ OBS SDK / Qt6)

ใช้สำหรับทดสอบ Logic ของ State Machine (Pure C++17):

```powershell
cmake --preset windows-x64-tests
cmake --build --preset windows-x64-tests
ctest --preset windows-x64-tests --output-on-failure
```

### 2. Build OBS Studio Plugin (`.dll`)

เมื่อวาง OBS SDK + Qt6 ไว้ใน `.deps/` เรียบร้อยแล้ว:

```powershell
cmake --preset windows-x64
cmake --build --preset windows-x64-relwithdebinfo
```

หรือระบุ `CMAKE_PREFIX_PATH` เอง:

```powershell
cmake -S . -B build_x64 -G "Visual Studio 17 2022" -A x64 `
  -DCMAKE_PREFIX_PATH="C:/deps/obs-studio;C:/deps/obs-deps-qt6;C:/deps/obs-deps"
cmake --build build_x64 --config RelWithDebInfo
```

ไฟล์ที่ได้จะอยู่ที่:
- `build_x64/RelWithDebInfo/obs-camera-switcher.dll`
- `build_x64/RelWithDebInfo/data/locale/en-US.ini`

---

### 3. Build อัตโนมัติบน GitHub Actions (ไม่ต้องติดตั้ง Visual Studio ในเครื่อง)

โปรเจกต์นี้มี GitHub Actions Workflow ที่พร้อมใช้งานใน `.github/workflows/build-windows.yml`:
1. Push โค้ดขึ้น GitHub Repository
2. ไปที่แท็บ **Actions** -> รัน **Build Windows x64 (OBS Plugin & Unit Tests)**
3. ระบบจะรัน `switcher-unit-tests` ดาวน์โหลด OBS 31.0.1 SDK + Qt6 และคอมไพล์ `obs-camera-switcher.dll` ให้อัตโนมัติ พร้อมอัปโหลดเป็น Artifact (`obs-camera-switcher-windows-x64`) ให้ดาวน์โหลดไปติดตั้งใน OBS ได้ทันที

---

## Installation / วิธีติดตั้งลง OBS Studio

### Option A: User-level Plugin Folder (แนะนำ / Recommended — ไม่ต้องใช้สิทธิ์ Admin)

คัดลอกไฟล์ไปวางที่ `%ProgramData%\obs-studio\plugins\obs-camera-switcher\` (หรือ `%APPDATA%\obs-studio\plugins\obs-camera-switcher\`):

```text
C:\ProgramData\obs-studio\plugins\obs-camera-switcher\
├── bin\
│   └── 64bit\
│       └── obs-camera-switcher.dll
└── data\
    └── locale\
        └── en-US.ini
```

### Option B: System-level OBS Studio Installation

คัดลอกไฟล์ไปที่โฟลเดอร์ติดตั้ง OBS Studio (ค่าเริ่มต้น `C:\Program Files\obs-studio`):

```powershell
Copy-Item "build_x64\RelWithDebInfo\obs-camera-switcher.dll" "C:\Program Files\obs-studio\obs-plugins\64bit\"
New-Item -ItemType Directory -Force "C:\Program Files\obs-studio\data\obs-plugins\obs-camera-switcher\locale"
Copy-Item "data\locale\en-US.ini" "C:\Program Files\obs-studio\data\obs-plugins\obs-camera-switcher\locale\"
```

---

## Usage in OBS Studio / วิธีใช้งานใน OBS Studio

1. เปิด **OBS Studio** (30.0+ / 31.0+)
2. ไปที่เมนูด้านบน **Docks** -> เลือก **Camera Switcher** (สามารถลากไปวาง/ปักหมุดรอบหน้าจอ OBS ได้เหมือน Dock ปกติ)
3. กดปุ่ม **Settings (⚙)** เพื่อตั้งค่า:
   - **Tab: Cameras**:
     - **Scene Mode**: ตั้งชื่อกล้อง (เช่น `Cam 1 - Wide`) แล้วเลือก OBS Scene ที่ต้องการ
     - **Source Mode**: เลือก **Target Scene** ที่มีกล้องทั้งหมดอยู่ แล้วผูกแต่ละปุ่มเข้ากับชื่อ Source ของกล้องแต่ละตัวใน Scene นั้น
   - **Tab: DSK / Overlays**: เพิ่มปุ่ม Overlay (เช่น `Logo`, `Lower Third`) โดยเลือก Scene เป้าหมาย (หรือเลือก `(Active / Target Scene)` เพื่ออ้างอิง Scene ที่ออกอากาศอยู่) และชื่อ Source
   - **Tab: Title Bar (VDO)**: เพิ่ม/แก้ไขรายการวิดีโอ Title Bar เลือกไฟล์ `.mp4`/`.webm`/`.mov`, ใส่ข้อความพาดหัว (Optional Title Text), เลือกตำแหน่ง (`Lower Third`, `Fullscreen`, `Top Bar`), และตั้งค่า `Loop` หรือปล่อยว่างเพื่อให้ซ่อนอัตโนมัติเมื่อเล่นจบ
4. การควบคุม:
   - คลิกปุ่มในแถว **PVW (Preview)** เพื่อเตรียมกล้องถัดไป (ไฟเขียว)
   - กด **CUT** เพื่อตัดภาพขึ้น **PGM (Program)** ทันที, กด **AUTO** เพื่อสลับภาพด้วย Transition และระยะเวลา (ms) ที่เลือกไว้, หรือลาก **T-Bar** เพื่อค่อยๆ ผสมภาพด้วยมือ (ใน Studio Mode)
   - คลิกปุ่มในแถว **PGM (Program)** เพื่อตัดกล้องนั้นออกอากาศทันที (ไฟแดง)
   - คลิกปุ่มในแถบ **DSK / OVERLAYS** เพื่อเปิด/ปิดกราฟิกทับภาพได้ตลอดเวลา หรือกด **CLEAR ALL** เพื่อปิดทั้งหมดทันที
   - กด **+ Add VDO** ในแถบ **TITLE BAR (VDO)** เพื่อเพิ่มไฟล์วิดีโอในคลิกเดียว คลิกปุ่มวิดีโอเพื่อเล่นทับจอ (ไฟสีฟ้า `PLAYING`) หรือกด **STOP** เพื่อหยุดและซ่อนทันที
