# LineFollowingRobot

Robot dò line dùng Black Pill STM32F411, QTR-8A, driver TB6612FNG và cảm biến khoảng cách VL53L1X. Bảng dưới đây là cấu hình dây đã chốt, đồng bộ với [Config.h](Config.h) và [RangeBus.cpp](src/tof/RangeBus.cpp).

## Phần cứng và quy ước

- Phíp lỗ 7×9 cm đặt nằm ngang: **90 mm ngang × 70 mm dọc**.
- QTR và ToF cùng phía cạnh dài đầu xe. QTR nhìn xuống sàn; ToF nhìn thẳng về trước.
- Pin và công tắc nguồn ở cạnh dài đối diện.
- QTR/ToF có thể hàn dây trực tiếp lên bo, đầu đực còn lại cắm vào jump cái trên phíp.
- U1 = F411; U2 = TB6612FNG; U3 = LM2596; J1 = giắc QTR; J2 = giắc ToF; S0 = công tắc MTS-102.
- **Tên PA/PB là tên chân in trên F411. Số J1/J2 là thứ tự giắc tự làm trên phíp, không phải số chân IC hoặc thứ tự mặc định của module.** Đánh dấu chân 1 ở cả giắc và cáp.
- Hướng dẫn không triển khai dây đầu ra motor và không dùng tụ gốm X7R 10 µF. Các tụ 104 chân cắm vẫn được sử dụng.

## 1. Hai hàng pad và nguồn chung

Hai hàng pad ở cạnh ngắn là **pad tách rời**. Muốn dùng làm đường nguồn, phải hàn dây đồng nối dọc từng hàng:

| Đường nguồn | Nguồn cấp | Nối đến |
|---|---|---|
| **BUS_GND** | Pin âm, LM2596 IN−/OUT− | GND của tất cả module và các nhánh linh kiện |
| **BUS_3V3** | LM2596 OUT+, chỉnh **3,30 V** | F411, QTR, ToF và VCC của TB6612 |
| **VBAT_SW** — đi riêng | Pin dương sau công tắc | LM2596 IN+ và TB6612 VM |

Kiểm tra mỗi hàng đã thông điện dọc hàng và hai hàng không chạm nhau. Không đưa VBAT_SW vào hàng BUS_3V3.

### Pin 2S, MTS-102 và LM2596

| Thành phần / chân | Đi về đâu |
|---|---|
| Pin 2S dương | MTS-102 COM |
| Pin 2S âm | BUS_GND |
| MTS-102 COM | Pin dương; đo xác nhận chân COM trước khi hàn |
| Một chân ngoài MTS-102 | Tạo đường VBAT_SW |
| Chân ngoài còn lại MTS-102 | Để hở, không nối GND |
| LM2596 IN+ | VBAT_SW |
| LM2596 IN− | BUS_GND |
| LM2596 OUT+ | BUS_3V3 |
| LM2596 OUT− | BUS_GND |

Chỉnh và đo đầu ra LM2596 trước khi cắm F411. Giữ nguyên các tụ có sẵn trên module buck.

## 2. F411 — chân nguồn và chân để dành

Trên Black Pill F411 thông dụng, hai chân 3V3 cùng một đường và các chân GND cùng một đường.

| Chân F411 | Kết nối |
|---|---|
| Một trong hai chân 3V3 | BUS_3V3 |
| Một trong hai chân GND | BUS_GND |
| Chân 3V3 và GND còn lại | Có thể để hở |
| 5V, VBAT | Để hở trong phương án cấp trực tiếp 3,3 V này |
| PC13 | LED có sẵn trên bo, không cần LED hoặc điện trở ngoài |
| PA11 / PA12 | Dành cho USB, không nối DIP |
| PA13 / PA14 | Dành cho SWD |

Khi cấp 3,3 V ngoài, tránh đồng thời cấp nguồn qua USB hoặc đầu 3V3 của ST-Link nếu chưa xác nhận mạch cách ly nguồn. Nhiều ST-Link clone có chân 3V3 là **đầu ra cấp nguồn**, không phải chân tham chiếu.

Các chân GPIO sử dụng được liệt kê đầy đủ theo từng module ở dưới. Không dùng Serial1 mặc định trên PA9/PA10 vì hai chân này đang dùng cho PWM và DIP. PA0 còn nối nút KEY trên nhiều Black Pill; không bấm KEY trong lúc đọc line.

## 3. F411 ↔ TB6612FNG — giữ cấu hình driver ban đầu

**AIN1 = PB12, AIN2 = PB15, BIN1 = PB14, BIN2 = PB13.**

| Chân TB6612FNG | Chân F411 / đường nguồn |
|---|---|
| PWMA | PA8 |
| AIN1 | PB12 |
| AIN2 | PB15 |
| PWMB | PA9 |
| BIN1 | PB14 |
| BIN2 | PB13 |
| STBY | PB10, đồng thời nối R1 xuống BUS_GND |
| VCC | BUS_3V3 |
| VM | VBAT_SW |
| GND thứ nhất | BUS_GND |
| GND thứ hai | BUS_GND |
| GND thứ ba | BUS_GND |

**Nối đủ cả ba chân GND của module TB6612FNG.** Có thể gọi chúng là GND1/GND2/GND3 để phân biệt trên bản vẽ; đây không phải số chân IC. Đi nhánh GND của driver về điểm nguồn riêng, tránh dẫn vòng qua GND của QTR. VCC và VM là hai đường cấp khác nhau.

Đầu ra AO1/AO2/BO1/BO2 đến motor nằm ngoài phạm vi hướng dẫn này.

## 4. QTR-8A — giắc J1, 10 chân

QTR dùng nguồn **3,3 V**. L1–L8 là vị trí mắt **từ trái sang phải theo hướng xe chạy**, không mặc định bằng số 1–8 in trên bo. Đối chiếu chiều lắp trước khi làm cáp.

| Chân J1 tự làm | Dây từ QTR | Đi về đâu trên phíp |
|---|---|---|
| 1 | GND | BUS_GND |
| 2 | VCC | BUS_3V3 |
| 3 | L1 — ngoài cùng bên trái | PA7 |
| 4 | L2 | PA6 |
| 5 | L3 | PA5 |
| 6 | L4 | PA4 |
| 7 | L5 | PA3 |
| 8 | L6 | PA2 |
| 9 | L7 | PA1 |
| 10 | L8 — ngoài cùng bên phải | PA0 |

Với bo có chức năng như QTR-8A Pololu:

- Nối hai pad **3.3V BYPASS** khi cấp 3,3 V. Không nối BYPASS khi cấp 5 V.
- LEDON có thể để hở vì đã có kéo lên sẵn.
- Các điểm GND trùng trên bo là cùng đường; chọn điểm thuận tiện để nối cáp.
- Đầu ra analog phụ thuộc VCC. Phương án này dùng 3,3 V để nối trực tiếp ADC F411.

Đặt C4 và C8 gần giắc nguồn QTR. Giữ cáp ngắn, cố định bó dây để tránh kéo bong pad cảm biến.

## 5. VL53L1X — giắc J2, 4 chân

| Chân J2 tự làm | Dây đến ToF | Đi về đâu trên phíp |
|---|---|---|
| 1 | GND | BUS_GND |
| 2 | VIN/VCC hỗ trợ 3,3 V của breakout thực | BUS_3V3 |
| 3 | SCL | PB6 |
| 4 | SDA | PB7 |

Đối chiếu đúng nhãn của breakout đang dùng; thứ tự chân trên breakout có thể khác J2. Với bản Pololu cấp qua VIN, để VDD hở; **không nối tắt VIN với VDD**. XSHUT/GPIO1 giữ mặc định trên breakout có kéo lên sẵn; nếu breakout thiếu kéo lên XSHUT thì xử lý theo sơ đồ của bo đó.

- R4/R5 chỉ lắp khi cần kéo lên I²C ngoài, và chỉ kéo về BUS_3V3.
- C9 đặt gần nguồn/GND của giắc ToF.
- Bus hiện dùng I²C phần mềm trong `RangeBus`, trên PB6/PB7.

## 6. DIP switch 4

Mỗi nút DIP có **hai chân tiếp điểm riêng**. Đo xác định cặp chân theo nút số 1–4 trên vỏ; không suy ra số chân theo cách đánh số IC DIP-8.

| Nút DIP | Một chân nối đến | Chân đối diện |
|---|---|---|
| Số 1 — hiệu chuẩn line | PA10, đồng thời nối R2 kéo lên | BUS_GND |
| Số 2 — lấy mẫu vạch ngang giao cắt | PB0, đồng thời nối R7 kéo lên | BUS_GND |
| Số 3 — lấy mẫu viền đích | PB8, đồng thời nối R8 kéo lên | BUS_GND |
| Số 4 — cho phép chạy | PB9, đồng thời nối R3 kéo lên | BUS_GND |

Tự nối chung bốn chân phía GND; giữ riêng bốn chân phía GPIO. Mỗi GPIO có một điện trở kéo lên **10 kΩ** riêng về BUS_3V3: PA10 dùng R2, PB0 dùng R7, PB8 dùng R8, PB9 dùng R3. OFF thì GPIO được kéo lên 3,3 V (HIGH); ON thì GPIO nối xuống GND (LOW).

Firmware đọc lựa chọn DIP 2/3 khi bắt đầu lượt chạy. Hai nút cùng ON khóa motor. Khi DIP 4 OFF và QTR đã hiệu chuẩn, bật cả 2 và 3 để xem trạng thái mẫu đích trên LED PC13. LED sáng nếu hai nhóm mẫu tách biệt, tắt nếu thiếu mẫu hoặc có chồng lấn.

## 7. Toàn bộ điện trở và LED ngoài

Các điện trở dùng công suất 1/4 W, không phân cực.

| Mã | Giá trị | Một đầu | Đầu còn lại |
|---|---|---|---|
| R1 | 10 kΩ | Điểm chung PB10–STBY | BUS_GND |
| R2 | 10 kΩ | BUS_3V3 | Điểm chung PA10–DIP số 1 |
| R3 | 10 kΩ | BUS_3V3 | Điểm chung PB9–DIP số 4 |
| R4 | 4,7 kΩ | BUS_3V3 | Điểm chung PB6–SCL; chỉ lắp nếu cần kéo lên ngoài |
| R5 | 4,7 kΩ | BUS_3V3 | Điểm chung PB7–SDA; chỉ lắp nếu cần kéo lên ngoài |
| R6 | 1 kΩ | PB5 | Anode A của LED báo ToF D1 |
| R7 | 10 kΩ | BUS_3V3 | Điểm chung PB0–DIP số 2 |
| R8 | 10 kΩ | BUS_3V3 | Điểm chung PB8–DIP số 3 |

R1–R5, R7 và R8 là các nhánh rẽ. Ví dụ R2:

```text
BUS_3V3 ── R2 10kΩ ──┬── PA10
                     │
                   DIP số 1
                     │
                  BUS_GND
```

R7 và R8 mắc tương tự R2, mỗi DIP dùng một điện trở riêng:

```text
BUS_3V3 ── R7 10kΩ ──┬── PB0
                     │
                   DIP số 2
                     │
                  BUS_GND

BUS_3V3 ── R8 10kΩ ──┬── PB8
                     │
                   DIP số 3
                     │
                  BUS_GND
```

R6 mắc nối tiếp LED D1; cathode K của LED về GND:

```text
PB5 ── R6 1kΩ ── A LED K ── BUS_GND
```

Nếu không dùng LED báo ngoài thì để hở nhánh PB5/R6. LED PC13 có sẵn trên F411 dùng cho trạng thái hiệu chuẩn, không cần điện trở ngoài.

## 8. Toàn bộ tụ — mắc song song nguồn/GND

**Tụ không mắc nối tiếp dây cấp nguồn hoặc dây tín hiệu.** Mỗi tụ đặt gần cặp chân nguồn tương ứng, chân tụ ngắn.

| Mã | Giá trị | Cực dương / đầu A | Cực âm / đầu B | Đặt sát |
|---|---|---|---|---|
| C1 | 470 µF/25 V | VBAT_SW | BUS_GND | TB6612 VM–GND |
| C2 | 470 µF/25 V | VBAT_SW | BUS_GND | LM2596 IN+–IN− |
| C3 | 100 µF/16 V | BUS_3V3 | BUS_GND | F411 3V3–GND |
| C4 | 100 µF/16 V | BUS_3V3 | BUS_GND | Giắc QTR VCC–GND |
| C5 | 104 = 100 nF/50 V, chân cắm | VBAT_SW | BUS_GND | TB6612 VM–GND |
| C6 | 104 = 100 nF/50 V, chân cắm | BUS_3V3 | BUS_GND | TB6612 VCC–GND |
| C7 | 104 = 100 nF/50 V, chân cắm | BUS_3V3 | BUS_GND | F411 3V3–GND |
| C8 | 104 = 100 nF/50 V, chân cắm | BUS_3V3 | BUS_GND | Giắc QTR VCC–GND |
| C9 | 104 = 100 nF/50 V, chân cắm | BUS_3V3 | BUS_GND | Giắc ToF nguồn–GND |

- **C1–C4 là tụ hóa có cực**; cực âm thường có vạch đánh dấu trên thân.
- **C5–C9 là tụ gốm không phân cực**, hai chân đổi chiều được.
- Giữ nguyên các tụ đã có trên module. Các tụ trên là tụ bổ sung gần đầu tải/đầu cấp.

Ví dụ C3 và C7 cùng lọc nguồn F411:

```text
BUS_3V3 ──┬────────────┬──────── F411 3V3
          │            │
        (+) C3        C7 104
        (−)100µF       │
          │            │
BUS_GND ──┴────────────┴──────── F411 GND
```

Thực dùng: **2 tụ 470 µF, 2 tụ 100 µF, 5 tụ 104, 5 trở 10 kΩ (R1, R2, R3, R7, R8), tối đa 2 trở 4,7 kΩ và 1 trở 1 kΩ**. Không có tụ 10 µF X7R hoặc tụ tại motor trong danh sách này.

## 9. Thứ tự kiểm tra và vận hành

1. Ngắt pin/USB, ướm socket và module; đánh dấu pin 1, BUS_GND, BUS_3V3 và VBAT_SW.
2. Nối từng hàng pad thành bus; kiểm tra thông mạch và không chập giữa các đường nguồn.
3. Đi dây nguồn, lắp tụ đúng cực; sau đó nối tín hiệu và các nhánh điện trở theo bảng.
4. Chỉnh buck 3,30 V trước khi cắm F411. Ngắt nguồn, cắm bo, cấp lại rồi đo tại các đầu tải.
5. Dùng firmware khớp bảng chân này. Để DIP số 4 OFF khi khởi động; firmware phải xác nhận trạng thái OFF trước khi cho phép chạy.
6. Để DIP 2, 3 và 4 OFF. Bật DIP 1, di chuyển xe ngang qua vạch cho đến khi từng mắt, kể cả hai mắt ngoài, đã thấy cả nền trắng lẫn vạch đen. PC13 nháy đều trong 3 giây đầu. Sau đó nếu còn thiếu độ tương phản, LED nháy theo nhóm: đếm số lần sáng giữa hai khoảng nghỉ dài để biết mắt đầu tiên còn thiếu (1 ở ngoài cùng bên trái, 8 ở ngoài cùng bên phải theo hướng xe chạy). Tiếp tục quét chính mắt đó qua trắng và đen trong khi giữ DIP 1 ON. PC13 sáng liên tục khi cả tám mắt đạt. Nếu vẫn báo cùng một số, kiểm tra mắt và dây tín hiệu tương ứng ở bảng J1 mục 4.
7. Bật DIP số 4 khi hiệu chuẩn đã đạt. LED ToF ngoài PB5 báo có khung đo mới; nó không thay thế kiểm tra khoảng cách. Firmware hiện tại có thể tiếp tục chạy nếu ToF mất liên lạc.

Các bảng mô tả **kết nối điện theo tên chân**. Vị trí chân và khoảng cách hai hàng socket cần đối chiếu bo thực; chưa phải bản hàn theo tọa độ từng lỗ.

## 10. Đo khi chạy trên sân

### Xem ADC của tám mắt khi thử phần cứng

Chọn **Tools → USB support → CDC (generic 'Serial' supersede U(S)ART)**, nạp sketch rồi mở **Serial Monitor** trên cổng USB của Black Pill. Để SW2, SW3 và SW4 OFF. Dữ liệu tự in khoảng 10 dòng/giây cả khi SW1 OFF. Bật SW1 rồi lần lượt đặt từng mắt lên nền và lên vạch ở độ cao đang sử dụng.

- `q1` đến `q8` là ADC thô 12 bit (0–4095), từ trái sang phải theo hướng xe chạy, tương ứng PA7 đến PA0. `span1` đến `span8` là giá trị lớn nhất trừ nhỏ nhất từ lúc bắt đầu lượt hiệu chuẩn. Ở trạng thái `OFF`, các cột span hiển thị 0. Ngưỡng đạt hiện tại là 200 cho từng mắt.
- `ms` là thời gian từ lúc khởi động. `sw1_on=1` khi đọc được mức LOW ở PA10. `state` là OFF, CAL hoặc READY. `led_on=1` là lệnh bật PC13. Trong CAL, `missing` từ 1–8 chỉ mắt đầu tiên thiếu độ chênh, 0 khi cả tám mắt đã đủ. Trong 3 giây đầu, LED đổi trạng thái mỗi 250 ms. Khi thiếu tương phản sau đó, khoảng tắt dài giữa các nhóm nháy giúp đếm số mắt.
- Nếu quét khi rời máy tính, giữ nguồn MCU và để SW4 OFF. Sau khi nối lại USB, gửi chữ thường `c` để đọc tối đa 128 mẫu gần nhất của quá trình hiệu chuẩn trong RAM. Gửi `s` để xem lại dữ liệu trực tiếp. Gửi `d` để đọc bản ghi chạy xe như mục dưới. Reset hoặc mất nguồn sẽ xóa lịch sử. Xem mục 2 về cấp nguồn khi nối USB.

### Ghi dữ liệu chạy

1. Để ghi dữ liệu, chọn **USB support → CDC (generic 'Serial' supersede U(S)ART)** khi biên dịch. Chọn phiên bản Black Pill có HSE khớp ký hiệu thạch anh trên bo. Chạy và hiệu chuẩn như mục 9.
2. Khi gặp đoạn cần xem, tắt DIP 4 và giữ nguồn cho MCU. Mở Serial Monitor qua USB theo cách cấp nguồn đã kiểm tra ở mục 2, gửi chữ thường `d`. Mỗi lần bật chạy lại sẽ bắt đầu bản ghi mới. Mất nguồn hoặc reset sẽ xóa bản ghi.
3. CSV giữ 2048 lần đọc QTR gần nhất. `us` là thời điểm vừa đọc xong theo đồng hồ micro giây 32 bit. Lấy hiệu hai dòng liền nhau để biết chu kỳ thực. Thời gian tạm dừng vì ToF cũng tạo khoảng trống trong bản ghi. `q1` đến `q8` là độ đen đã hiệu chuẩn từ trái sang phải, theo thang 0–255. `mode` lần lượt là 0 chờ line giữa, 1 bám line, 2 kiểm tra nhánh phía trước, 3 vừa mất line, 4 quay tìm lại, 5 dừng khi bộ nhớ đường đi đầy hoặc các lối quan sát được không khớp với ngã rẽ đã lưu, 6 nhận mẫu học hoặc nhận đích. Ở trạng thái 5/6 xe giữ lệnh dừng và bản ghi được giữ lại đến lượt chạy kế tiếp. Hai cột PWM là lệnh có dấu sau bước giới hạn của driver.
4. Để so sánh tốc độ, quay video từ trên cao, ghi thời gian từ Start đến Meta, vị trí mất vạch và điện áp pin của mỗi lượt. So các lượt trên cùng mặt sân và cùng luật giao cắt. Để đo vận tốc trên đoạn thẳng, dùng khoảng cách thực giữa hai mốc chia cho thời gian cùng một điểm trên thân xe đi qua hai mốc.

### Nhận đích theo viền thật

Xe đo thời gian dãy QTR nhìn thấy một cụm đen liên tục tới cả hai mép. Khoảng đo tính cả sai số do vạch đi qua giữa hai lần lấy mẫu. Cách nhận này áp dụng khi vào ô qua một cạnh ngang, ngay sau cạnh đó cả dãy nhìn thấy nền trắng. Có thể thử ngay trên một mẫu viền và line cùng vật liệu với sân.

1. Hiệu chuẩn QTR. Tắt DIP 4, bật riêng DIP 2, đặt xe trên line dẫn vào một giao cắt bình thường, rồi bật DIP 4. Xe dừng sau khi ghi nhận vạch ngang đầu tiên. Tắt DIP 4.
2. Bật riêng DIP 3 và làm tương tự trên đường dẫn vào ô đích. Xe dừng khi đã thấy viền rồi thấy nền trắng liên tiếp. Chạy lại từng kiểu từ các hướng và tốc độ tiếp cận đại diện, nhất là giao cắt nhanh nhất và viền đích chậm nhất. Firmware gộp mẫu trong RAM đến khi reset hoặc ngắt nguồn.
3. Kiểm tra LED với DIP 2 và 3 cùng ON như mục 6. Khi đạt, tắt cả hai, đặt xe tại Start rồi bật DIP 4. Trong lượt chạy, xe chỉ báo đích khi tín hiệu phù hợp với mẫu viền và ngắn hơn nhóm mẫu giao cắt đã đo. Khi LED báo thiếu hoặc chồng lấn, xem log trước khi dùng chức năng đích. Viền đi lọt hoàn toàn giữa hai lần quét sẽ không tạo mẫu.

### Gặp nhánh cụt

Khi đang quay, xe tiếp tục theo hướng đã chọn đến khi QTR thấy line ở giữa trong hai lần quét liên tiếp. Nếu dãy mắt quay hết một vòng mà vẫn chưa gặp line, gạt SW4 về OFF để ngắt motor.

Xe chọn lối thẳng nếu còn line phía trước. Khi có cả hai lối bên và hết đường thẳng, xe thử phải trước. Xe lưu các lựa chọn theo thứ tự đi qua, tối đa 128 ngã rẽ trên đường đang thăm dò. Khi line ở giữa kết thúc và vẫn trắng sau khoảng chờ bắt lại line, xe quay tìm đường về. Trên đường về, xe đối chiếu các hướng ở giao cắt với lựa chọn đã lưu rồi thử lối còn lại. Nếu tất cả lối đã thử, xe trở về giao cắt trước đó. Cơ chế này dùng giao cắt có các lối phân biệt được theo hướng thẳng, trái, phải. Vòng kín quay lại cùng một giao cắt qua một đường khác có thể cho tín hiệu giống hệt giao cắt mới.

## Tài liệu linh kiện

- [Pololu QTR-8A: nguồn, BYPASS, LEDON và đầu ra analog](https://www.pololu.com/docs/0J12/all).
- [Toshiba TB6612FNG: nguồn và các chân điều khiển](https://www.pololu.com/file/0J86/TB6612FNG.pdf).
- [Breakout VL53L1X Pololu: VIN, VDD, SCL/SDA và XSHUT](https://www.pololu.com/product/3415).
- [WeAct: tài liệu Black Pill F401/F411](https://github.com/WeActStudio/WeActStudio.MiniSTM32F4x1).
