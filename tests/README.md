# Chan doan khong can USB (SW3)

Ban firmware nay thu thap du lieu de sua loi chay lo, chua phai bo PID da
hieu chinh tren xe. Nap lai toan bo sketch truoc khi thu. SW2/PA11 van
khong su dung. SW4 OFF dung dong co ngay. De SW4 OFF truoc khi doi che do.

Cap nhat 2026-12-01: nguoi dung xac nhan bai cam bien va chieu sua lai deu
dung. Hai lan thu PWM 65 / 2 giay duoc khoang 103 cm; lech trai/phai thay
doi khoang 2-3 cm, nen chua dat bu co dinh cho mot ben. Toc do trung binh
ban dau duoc dat 515 mm/s tai PWM 65. So do duoc dung cho mo phong va
chan doan; khong con dung no de ra lenh tien mu o goc.

Ban moi dung PD truc tiep theo vi tri line, bo CHECK/ADVANCE/TURN va bo tien
mu 145 mm. Xe giu huong cham toi da 20 ms, tim co gioi han toi 0.9 giay,
xac nhan line 12 ms va giu toc do cua them 200 ms sau khi bat lai. Neu tim
het thoi gian, xe dung cho; dat line hep vao giua on dinh 250 ms se tu chay
lai, khong can gat SW4.
SW4 OFF luon dung ngay. O che do bam line (SW3 OFF), LED nhay cham khi
RECOVER, nhay nhanh khi dung cho sau loi, sang lien tuc khi dang FOLLOW.

| Muc dich | SW1 | SW3 | SW4 |
| --- | --- | --- | --- |
| Xem cam bien bang LED PC13 | ON, da calibration | ON | OFF |
| Thu chieu sua lai, nhac banh khoi san | ON, da calibration | ON | ON |
| Do quang chay thang PWM 65 trong 2 giay | OFF | ON | OFF it nhat 0.1 s, roi ON |
| Bam line binh thuong | ON, da calibration | OFF | ON |

Calibration: giu mat quang o dung do cao 1-2 mm, gat SW1 OFF -> ON, dua
**tat ca 8 mat** qua ca nen trang va line den trong 3 giay. LED nhay nhanh
neu calibration that bai; thu lai bang SW1 OFF -> ON. Sau khi thanh cong,
giu SW1 ON trong bai thu cam bien.

**Bai 1: SW3 ON / SW1 ON / SW4 OFF.** Di chuyen line duoi hang mat;
trai/phai tinh theo chieu xe di toi. Moi vi tri giu 1-2 giay.

| Vi tri line | LED PC13 mong doi |
| --- | --- |
| Tat ca mat tren nen trang | Tat |
| Line phia trai xe | 1 nhay moi giay |
| Line giua 2 mat giua | Sang lien tuc |
| Line phia phai xe | 2 nhay moi giay |
| Ca hai mep cung den / vach den rong | 4 nhay moi giay |

Neu nen trang cho 4 nhay, hoac trai/phai bi dao, bao lai hien tuong truoc
khi tang PID. Day la cach phan biet dao cuc tinh mau va dao thu tu mat.

**Bai 2: nhac ca hai banh khoi san, giu SW3/SW1 ON, bat SW4.** O line
giua, hai banh phai quay tien. O line trai, banh phai phai nhanh hon banh
trai; o line phai thi nguoc lai. Banh trong co the dung/quay lui khi line sat
mep; o giua thi ca hai phai quay tien. Nen trang / vach rong thi banh dung.
Ghi lai banh quay lui, dung, hoac phan ung nguoc. Tat SW4 truoc khi dat xe
xuong san. Che do nay chi thu chieu sua lai, bo qua logic quay/tim line.

**Bai 3: do toc do tren san.** Chon cho trong, SW4 OFF, SW3 ON, SW1 OFF.
Danh dau vi tri truc banh, bat SW4. Xe yeu cau PWM 65 hai banh trong 2 giay
roi tu dung; khong can line va khong tu lap lai. Do quang dich chuyen truc
banh, ghi xe lech trai/phai. Lam 2 lan; gat SW4 OFF it nhat 0.1 s truoc
moi lan. Neu khong chay / chi mot banh chay, bao lai, chua tu tang PWM.
Vat can ToF huy bai thu; khong dung ket qua mot lan bi huy.

Gui lai theo mau:

```text
LED: nen trang = ...; line trai = ...; giua = ...; phai = ...
Banh o line giua: trai ...; phai ... (tien/lui/dung)
Line trai: banh ... nhanh hon. Line phai: banh ... nhanh hon.
PWM 65 / 2 giay: lan 1 ... cm, lan 2 ... cm; xe lech ...
```

Phep do tu dung yen bao gom tang toc/dung; chi la diem hieu chinh ban dau.
Toc do uoc luong khong con la dieu kien cho phep quay. Tim line
het thoi gian se dung cho; mot lan thoang thay line khong du de chay lai,
nhung line hep o giua on dinh 250 ms se cho phep tu phuc hoi.

# USB diagnostics (when available)

USB CDC / 115200, newline commands: `observe`, `follow`, `pulse LEFT RIGHT MS`,
`mark white|black|left|center|right|none`, `cal`, `help`.
`observe` disables motors but previews steering. `follow` explicitly rearms
following. SW3 must be OFF for USB motion commands. `pulse` requires SW4,
accepts +/-110 PWM for 50-3000 ms, and cancels on USB disconnect, obstacle,
or SW4 OFF. SW3's offline pulse intentionally works without USB.

CSV at 25 Hz and state changes includes all raw ADC / normalized strengths,
calibration validity, position, loop interval, mode, stopped fault, P/I/D,
target and applied wheel PWM, turn side and estimated advance. `cal` reports
min/max/span. Raw values are observable before calibration. TX is chunked at
32 bytes per loop, never waiting for the host; `dropped` counts skipped rows.
`error_um`/`filtered_um` are micrometers; P/I/D fields are PWM times 100;
strength/peak/severity are 0-1000. `line_mode`: 0=OFF, 1=CALIBRATING, 2=READY,
3=FAILED. In observe/bench, target PWM is a preview; applied PWM is the actual
output. Preview reports WAIT because it bypasses corner/search decisions.

# Controller checks

Run from the repository root with a native C++ compiler:

```powershell
c++ -std=c++11 -Wall -Wextra -Werror -Itests tests/control_test.cpp -o "$env:TEMP\line_robot_control_test.exe"
& "$env:TEMP\line_robot_control_test.exe"
c++ -std=c++11 -Wall -Wextra -Werror "-DROBOT_CALIBRATED_SPEED_MM_S=0.0f" -Itests tests/control_test.cpp -o "$env:TEMP\line_robot_uncalibrated_test.exe"
& "$env:TEMP\line_robot_uncalibrated_test.exe"
c++ -std=c++11 -Wall -Wextra -Werror -Itests tests/diagnostics_test.cpp -o "$env:TEMP\line_robot_diagnostics_test.exe"
& "$env:TEMP\line_robot_diagnostics_test.exe"
c++ -std=c++11 -Wall -Wextra -Werror -Itests tests/sketch_test.cpp -o "$env:TEMP\line_robot_sketch_test.exe"
& "$env:TEMP\line_robot_sketch_test.exe"
```

For MSYS2, add its compiler directory to `PATH` first so the compiler and test
executable can find their runtime DLLs. `Arduino.h` here is a host test shim.
These checks exercise the controller and motor ramp, not STM32 peripherals.

# Current controller: direct position PD

The controller now uses the measured lateral line position directly, following
[Pololu's continuous position-PID approach](https://www.pololu.com/docs/0J21/7.c).
It does not derive a weak steering gain from a pure-pursuit waypoint model.

- `LINE_KP_CENTER/EDGE`: 3.0 to 3.5 PWM/mm as error/rate severity rises.
- `LINE_KD_CENTER/EDGE`: 0.08 to 0.10 PWM*s/mm, using actual elapsed time and
  filtered error rate. Pause/reacquisition suppresses derivative kick.
- `LINE_KI = 0`: integral is disabled for this baseline. The floor tests did
  not show a repeatable one-sided bias. If enabled later, I is bounded and
  additions that deepen saturation are rejected.
- Outside wheel stays at adaptive base PWM; only the inside wheel is reduced.
  The previous `base +/- correction` accelerated the outside wheel during the
  hardest turns. Base remains 85 on straights and drops toward 65 into curves.
- A clearly offset visible stripe cannot command a turn away from its side
  because of a D transient. Countersteering near center remains possible.
- Reverse assist is progressively allowed only toward the edge of the array.
  In the raised-wheel bench test, the inside wheel can stop/reverse when the
  line is far off center. With the line centered, both wheels turn forward.

# Decisions and recovery

Right-angle preview update: a confirmed one-sided mark starts recovery without
the normal 20 ms hold and keeps that side for at most 600 ms, then stops rather
than automatically sweeping the opposite way. Direction memory is 350 ms;
braking memory is 150 ms and a narrow centered continuation clears it in 30 ms.
This addresses the user's report that the sensor row was about 70 mm past a
corner while the axle remained about 70 mm before it, with wrong turns mainly
on left corners. PD gains, curve filters and wheel mixing are unchanged.

Only WAIT / FOLLOW / RECOVER / FAULT remain. In FOLLOW, a broad oblique stripe
is still a position observation: there is no width-triggered corner script.
One-sided wide marks or a separate edge branch plus a central cluster cap the
base at corner PWM before the selected centroid moves. Two consecutive samples
confirm a side cue. It remains valid for 350 ms, covering roughly one 154 mm
lookahead traversal at measured speed; the user reported about 70 mm of sensor
overrun before rotation, already near the old 150 ms memory limit. Early braking
memory remains 150 ms so curve exit acceleration is not held down for 350 ms.
A centered narrow straight continuing for 30 ms, or a strong opposite line,
clears the stored cue. These cues never force a turn while a usable stripe is
visible and never authorize a blind forward movement.
The former CHECK / ADVANCE / TURN paths and the blind 145 mm advance are
removed. With both edges black, the car crosses slowly and straight. It does
not infer a required route through a symmetric junction from an example map.

After three missing frames, recovery holds the previous slow steering for
20 ms, then searches toward the latest strong side observation. Tiny
countersteering errors near center cannot overwrite that evidence. A separate
edge mark is remembered correctly even when the selected central cluster's
position is exactly zero. Ordinary strong evidence expires after 150 ms;
the confirmed broad/branch cue described above lasts longer.

Recovery uses PWM 65 (the measured floor-test operating point), rather than
an unmeasured PWM-48 pivot. While a stripe is visible during recovery, slow PD
keeps steering to it while confirming it for 12 ms. It no longer brakes blindly
the instant an edge first catches the stripe. With a fresh confirmed side cue,
recovery skips the 20 ms hold, pivots toward that side immediately after loss
confirmation, and stops after at most 600 ms instead of sweeping the opposite
way. Without that cue, first sweep is at most 400 ms, then one opposite sweep;
the full recovery is capped at 900 ms. Unknown-side
loss waits stationary until 80 ms before searching. Glimpses do not reset the
deadline. Reacquisition stays at corner speed for 200 ms. After timeout, the
stopped robot accepts a centered narrow stripe stable for 250 ms and resumes
slowly. A candidate first seen just before the deadline may finish its 12 ms
confirmation; it never gets a new search budget. SW4 OFF cuts power immediately.

`advance_mm` is retained as a zero-valued legacy CSV column. The third
`updateFollower` argument is retained for source compatibility but does not
authorize blind movement. `Kinematics.h` is only the open-loop speed estimate,
not the steering controller.

# Geometry and floor data

User measurements: STM32F411CE, 25 MHz HSE, TB6612FNG, 6 V / 1000 RPM N20
motors without encoders, nominal 7.4 V 2S, wheel diameter 45 mm, wheel track
126 mm, forward sensor offset 154 mm, 18 mm line and approximately 8 mm eye
pitch (56 mm between end centers). The standard Pololu array's 9.525 mm pitch
does not override the user's installed measurement. Deadband is 1.2 mm.

Measured PWM-65 pulse: approximately 1030 mm in 2000 ms, repeated twice,
with slight drift varying left/right. The initial average speed is therefore
515 mm/s. No fixed motor trim is justified by those observations. This average
includes starting/stopping and does not identify the steady motor curve,
friction, lag, slipping, or speed as battery voltage changes. It is not encoder
feedback and is not used as a turning timer.

# Closed-loop track simulation

Build with a native compiler and run from the repository root:

```powershell
c++ -O2 -std=c++11 -Wall -Wextra -Werror -Itests tests/track_sim.cpp -o "$env:TEMP\line_robot_track_sim.exe"
& "$env:TEMP\line_robot_track_sim.exe" --stress
& "$env:TEMP\line_robot_track_sim.exe" --s-stress
& "$env:TEMP\line_robot_track_sim.exe" --extended
```

The simulator drives the real `readLine`, controller and motor ramp from a
2D differential-drive plant. Each analog eye samples an 18 mm polyline stripe
at the measured 8 mm pitch / 154 mm lookahead. The plant includes first-order
motor lag and a PWM dead zone; these are ASSUMPTIONS, not identified motor
properties. Each assumed wheel curve is anchored at 515 mm/s at PWM 65.

- `--stress`: sharp 90-degree corners and quarter circles of radii 100, 150,
  250, 400 mm, both directions; lag 20/60/120 ms; dead zone 0/20/35 PWM;
  wheel bias -3%/0/+3%; sensor noise +/-30 ADC; initial offset 5 mm and heading
  error 0.015 rad. Total 270 cases.
- `--s-stress`: opposite quarter circles separated by only 170 mm of straight,
  radii 100/150/250 mm with the same disturbances: 162 cases.
- `--extended`: deflections 45/90/135/144 degrees plus 180-degree arcs, both
  directions, 20/60 ms motor lag: 96 cases. A zero-radius 180-degree retracing
  of the incoming line is a dead end, not an observable separate curve, so it
  is excluded from this completion test.
- `--extended-stress`: extended geometry with all assumed plants/disturbances.
- `--acute-trace`: print observations and commands around a sharp 135-degree
  deflection for diagnosing direction-memory regressions.

The earlier implementation completed the original 270 cases but accumulated
49.902 s with no visible line and triggered 107 blind advances. The direct-PD
version reduced those losses substantially without any blind advances; the
final values are printed on each run. The S-bend sweep completed without
missing the line in the tested assumed plants.

Completion means reaching the outgoing straight with appropriate heading;
RMS error, total missing-line time and recovery counts are also reported.
These metrics do not prove optimal lap time, adherence at every intermediate
point, arbitrary branch selection, maze solving, a correct finish detector,
or stability on the actual floor. Simulation is a reproducible regression
layer; the robot still supplies the final validation.

The extra first-search-sign counter is diagnostic, not an all-cases acceptance
criterion. In the current 270-case right-angle/quarter-curve sweep it reports
zero initial pivots opposite the bend. Some 135/144-degree sharp corners with
the assumed 120 ms motor lag still report an initially opposite search despite
eventual completion. The full-suite completion count must not be read as proof
that every sharp-corner transient is smooth or direction-perfect.

# Firmware build

The installed STM32 core 3.1.0 BLACKPILL_F411CE variant uses 25 MHz HSE;
select it rather than its 8 MHz variant. PWM remains 20 kHz and control 500 Hz.

```powershell
arduino-cli compile --fqbn "STMicroelectronics:stm32:GenF4:pnum=BLACKPILL_F411CE,xserial=generic,usb=CDCgen,xusb=FS,opt=osstd,dbg=none,rtlib=nano,upload_method=OpenOCDSTLink" .
```
