"""Generate the wiring reference with Python's standard library. No dependencies."""
from pathlib import Path
from html import escape
import csv

ROOT = Path(__file__).resolve().parent
BLUE, GREEN, PURPLE, RED, GRAY = '#1664b4', '#087960', '#7754a4', '#b74025', '#475569'

def text(x, y, value, size=22, color='#16283a', weight=400):
    return f'<text x="{x}" y="{y}" font-size="{size}" fill="{color}" font-weight="{weight}">{escape(str(value))}</text>'

def box(x, y, w, h, title, lines=(), color=BLUE):
    return (f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="8" fill="white" stroke="{color}" stroke-width="3"/>'
            + text(x+16, y+32, title, 23, color, 700)
            + ''.join(text(x+16, y+62+i*28, line, 19) for i, line in enumerate(lines)))

def wire(points, color=BLUE, width=4, dash=False):
    d = ' stroke-dasharray="9 7"' if dash else ''
    return f'<polyline points="{points}" fill="none" stroke="{color}" stroke-width="{width}"{d}/>'

def save_svg(name, body, height):
    svg = (f'<svg xmlns="http://www.w3.org/2000/svg" width="1400" height="{height}" viewBox="0 0 1400 {height}">'
           '<style>text{font-family:Segoe UI,Arial,sans-serif}</style><rect width="100%" height="100%" fill="#fbfcfe"/>'
           + body + '</svg>')
    (ROOT / name).write_text(svg, encoding='utf-8')

# Spatial plan: block locations, not a module footprint or a solder-side artwork.
p = text(50, 48, 'BỐ TRÍ PHÍP LỖ • BLACK PILL F411', 34, weight=700)
p += text(50, 83, 'Mặt linh kiện nhìn từ trên • vùng bố trí tham khảo 90 × 120 mm • lưới 2,54 mm', 22)
p += '<defs><pattern id="holes" width="18" height="18" patternUnits="userSpaceOnUse"><circle cx="9" cy="9" r="2" fill="#d0c4a5"/></pattern></defs>'
p += '<rect x="55" y="155" width="630" height="840" rx="10" fill="#f5efdd" stroke="#8c7b50" stroke-width="3"/>'
p += '<rect x="55" y="155" width="630" height="840" fill="url(#holes)"/>'
p += text(190, 135, '↑ ĐẦU XE / CẢM BIẾN', 23, GREEN, 700)
p += box(85, 180, 280, 98, 'J1 • QTR-8A', ['10 chân: GND, 3V3, L1…L8'], GREEN)
p += box(450, 180, 205, 98, 'J2 • ToF', ['GND 3V3 SCL SDA'], PURPLE)
p += box(392, 325, 170, 90, 'DIP 4', ['ON nối GND'], PURPLE)
p += box(585, 325, 70, 90, 'LED', ['PB5'], PURPLE)
p += box(130, 455, 175, 371, 'F411', ['Hai hàng socket', 'PA0…PA7', 'hướng về J1', '', 'Chừa SWD', '', 'USB hướng đuôi'], BLUE)
p += '<rect x="180" y="800" width="75" height="30" rx="4" fill="#a8b4c0"/>'
p += box(410, 465, 160, 160, 'TB6612', ['Tín hiệu bên trái', 'VM / motor', 'hướng bên phải'], RED)
p += box(586, 465, 70, 85, 'ML', ['A1/A2'], RED)
p += box(586, 560, 70, 85, 'MR', ['B1/B2'], RED)
p += box(350, 725, 301, 147, 'LM2596 → 3,30 V', ['IN: pin 2S sau công tắc', 'OUT: nguồn logic 3,3 V', 'Chừa chỗ đo / chỉnh áp'], RED)
p += box(85, 905, 275, 65, 'PIN 2S → S0', [], RED)
p += box(435, 905, 220, 65, 'GND★ tại nguồn', [], GRAY)
p += wire('160,278 110,278 110,560 130,560', GREEN, 7)
p += wire('305,525 410,525', BLUE, 7)
p += wire('305,655 330,655 330,295 550,295 550,278', PURPLE, 4, True)
p += text(735, 190, 'CÁCH SẮP XẾP', 26, weight=700)
notes = [
    ('1. J1 ở phía đầu xe', ['Dây QTR ngắn, xa LM2596 và dây motor.', 'QTR đặt dưới đầu xe, mắt cách sàn ~3 mm.']),
    ('2. Black Pill cắm socket', ['Ướm bo thật để lấy khoảng cách hai hàng.', 'Không suy ra thứ tự chân từ hình khối này.']),
    ('3. TB6612 sát giắc motor', ['470 µF/25 V + 100 nF sát VM–GND.', 'Mỗi motor: 100 nF hàn ngay hai cực.']),
    ('4. Buck và pin ở phía đuôi', ['Dây nguồn đi riêng khỏi bó tín hiệu ADC.', '3,3 V chia nhánh từ OUT+, không qua GPIO.']),
    ('5. DIP và LED dễ thao tác', ['SW1: hiệu chuẩn; SW4: cho phép motor.', 'SW2, SW3 dự phòng; PA11/12 để USB.']),
    ('6. Lật mặt hàn sẽ đảo trái/phải', ['Đo thông mạch theo TÊN CHÂN từng bo.', 'Các nét trên hình chỉ hướng tuyến dây.']),
]
for i, (title, lines) in enumerate(notes):
    y = 235 + i*122
    p += text(735, y, title, 24, weight=700)
    p += ''.join(text(735, y+32+j*27, v, 21) for j, v in enumerate(lines))
p += text(735, 1000, 'Chưa có kích thước phíp / phiên bản module:', 20, RED)
p += text(735, 1030, 'đây là bố trí theo khối, chưa phải bản hàn từng lỗ.', 20, RED)
p += text(55, 1055, 'Giữ dây có vỏ cách điện tại chỗ giao nhau. Chỉ nối điện ở đúng điểm hàn đã đo xác nhận.', 21)
save_svg('bo-tri.svg', p, 1100)

# Point-to-point signal reference. Pin order is logical, not physical header order.
s = text(45, 48, 'SƠ ĐỒ NỐI DÂY • CẤU HÌNH CHÂN MỚI', 34, weight=700)
s += text(45, 82, 'Nối theo nhãn in trên bo • đây là thứ tự logic, không phải thứ tự chân vật lý của module', 22)
s += box(45, 140, 280, 390, 'QTR-8A • 3,3 V', [], GREEN)
s += box(515, 140, 310, 700, 'BLACK PILL F411', [], BLUE)
s += box(1030, 140, 325, 360, 'TB6612FNG', [], RED)
for i in range(8):
    y = 220+i*36
    s += text(65, y+6, f'L{i+1} (vị trí trái → phải)', 20, GREEN)
    s += wire(f'325,{y} 515,{y}', GREEN, 3)
    s += text(540, y+6, f'PA{7-i}', 21, BLUE, 600)
motor = [('PA8', 'PWMA'), ('PB12', 'AIN1'), ('PB15', 'AIN2'), ('PA9', 'PWMB'), ('PB14', 'BIN1'), ('PB13', 'BIN2'), ('PB10', 'STBY')]
for i, (pin, label) in enumerate(motor):
    y = 205+i*36
    s += text(735, y+6, pin, 21, BLUE, 600)
    s += wire(f'825,{y} 1030,{y}', RED, 3)
    s += text(1050, y+6, label, 21, RED, 600)
s += text(1050, 478, 'AO1/AO2 → trái; BO1/BO2 → phải', 18)
s += box(45, 585, 280, 225, 'DIP • ON nối GND', ['SW1 → PA10: hiệu chuẩn', 'SW2 → PB0: dự phòng', 'SW3 → PB8: dự phòng', 'SW4 → PB9: motor'], PURPLE)
s += wire('325,690 515,690', PURPLE, 4)
s += text(540, 602, 'PB6 → SCL', 22, PURPLE, 600)
s += text(540, 642, 'PB7 → SDA', 22, PURPLE, 600)
s += text(540, 747, 'PB5 → 1 kΩ → LED → GND', 20, PURPLE)
s += text(540, 789, 'PC13: LED có sẵn trên bo', 20)
s += box(1030, 565, 325, 245, 'VL53L1X • breakout', ['SCL ← PB6; SDA ↔ PB7', 'VIN/VCC ← 3,3 V (*)', 'GND ← GND chung', 'XSHUT / GPIO1: để mặc định', '(*) kiểm tra loại breakout'], PURPLE)
s += wire('825,596 940,596 940,630 1030,630', PURPLE, 3)
s += wire('825,636 905,636 905,670 1030,670', PURPLE, 3)
s += box(45, 890, 1310, 200, 'NGUỒN CHUNG • LOGIC 3,3 V / MOTOR TÁCH NHÁNH', [
    'Pin 2S (+) → công tắc S0 → chia nhánh: nguồn motor đang dùng và LM2596 IN+.',
    'LM2596 OUT+ = 3,30 V → chân 3V3 F411, QTR VCC, TB6612 VCC và ToF VIN/VCC phù hợp.',
    'Pin (−), buck IN−/OUT−, F411, QTR, TB6612 và ToF nối GND chung; dòng motor không đi qua mass QTR.',
    'Giữ nhánh motor N20 1000 RPM và giới hạn PWM hiện tại; phần chốt mua tập trung vào logic và lọc nhiễu.'
], RED)
s += text(45, 1140, 'QTR: nối 3.3V BYPASS khi VCC = 3,3 V; LEDON để hở nếu bo có kéo lên như bản Pololu.', 21, GREEN)
s += text(45, 1175, 'L1…L8 là vị trí thực trên xe. Nếu số 1 trên QTR nằm bên phải, đảo thứ tự số in trên QTR khi làm cáp.', 21)
s += text(45, 1210, 'Đổi dây VÀ nạp firmware mới cùng lúc. Rút nguồn pin trước khi thay dây; tránh cấp hai nguồn 3,3 V đồng thời.', 21, RED)
save_svg('so-do-noi-day.svg', s, 1250)

rows = [(f'QTR L{i+1} (trái sang phải)', f'F411 PA{7-i}', 'Analog 0–3,3 V') for i in range(8)]
rows += [(f'F411 {a}', f'TB6612 {b}', 'Tín hiệu logic 3,3 V') for a,b in motor]
rows += [('F411 PB6', 'ToF SCL', 'Kéo lên 3,3 V nếu chưa có trên module'), ('F411 PB7', 'ToF SDA', 'Kéo lên 3,3 V nếu chưa có trên module'),
         ('F411 PB5', 'R 1 kΩ → anode LED', 'Cathode LED → GND'), ('F411 PA10', 'SW1 một cực', 'Cực còn lại → GND; thêm kéo lên 10 kΩ'),
         ('F411 PB0', 'SW2 một cực', 'Dự phòng; cực còn lại → GND'), ('F411 PB8', 'SW3 một cực', 'Dự phòng; cực còn lại → GND'),
         ('F411 PB9', 'SW4 một cực', 'Cực còn lại → GND; thêm kéo lên 10 kΩ'), ('F411 PC13', 'LED sẵn trên bo', 'Không cần LED ngoài'),
         ('3,3 V từ buck', 'F411 3V3; QTR VCC; TB VCC; ToF VIN phù hợp', 'Không đưa pin 2S vào đây'),
         ('GND chung', 'Tất cả GND của các module', 'Mass motor có đường hồi riêng đến điểm nguồn'), ('QTR 3.3V BYPASS', 'Nối hai pad với nhau', 'Chỉ thực hiện ở nguồn 3,3 V và đúng loại bo')]
with (ROOT / 'bang-noi-day.csv').open('w', encoding='utf-8-sig', newline='') as f:
    w=csv.writer(f); w.writerow(['Từ', 'Đến', 'Ghi chú']); w.writerows(rows)

bom = [
    ('Tụ hóa 470 µF / 25 V, 105°C', '2', '1 sát TB6612 VM–GND; 1 ở đầu vào buck nếu dây pin dài. Mua loại có thông số ripple/ESR rõ ràng.'),
    ('Tụ hóa 100 µF / 10 V, 105°C', '2', '1 tại điểm chia nguồn 3,3 V; 1 tại giắc QTR VCC–GND. Giữ nguyên tụ gốc trên buck.'),
    ('Tụ gốm 100 nF (104), X7R, ≥25 V', '10', 'Dùng 6: VM TB, VCC TB, F411 3V3, QTR, và 1 sát hai cực mỗi motor; 4 dự phòng.'),
    ('Tụ gốm 10 µF / 16 V, X7R', '3', 'Gần F411, QTR và ToF, song song nguồn–GND. Chân ngắn; không nối vào đường tín hiệu ADC.'),
    ('Điện trở 10 kΩ, 1/4 W', '10', 'Dùng 3: STBY→GND; PA10→3V3; PB9→3V3. Dư để dự phòng.'),
    ('Điện trở 4,7 kΩ, 1/4 W', '5', 'Dùng tối đa 2: SDA→3V3, SCL→3V3 nếu module chưa có kéo lên. Không thêm mù khi đã có.'),
    ('Điện trở 1 kΩ + LED 3 mm', '5 + 2', 'Dùng 1 điện trở và 1 LED cho trạng thái ToF PB5.'),
    ('Phíp lỗ pad rời bước 2,54 mm', '1', 'Mua khoảng 100×150 mm hoặc theo diện tích khung xe. Ướm hết module trước khi cắt/hàn.'),
    ('Socket cái thẳng 1×20, bước 2,54 mm', '2', 'Cho Black Pill; xác nhận đúng số chân bo thực. Dùng socket cho TB6612 nếu cần tháo thay.'),
    ('Đầu nối có khóa 10 chân + 4 chân, kèm dây', '1 bộ mỗi loại', '10 chân cho QTR, 4 chân cho ToF. Có thể dùng JST-XH; đánh dấu pin 1 trên cả hai đầu.'),
    ('Đầu nối motor 2 chân / terminal vít chất lượng', '2 bộ', 'Chọn theo dòng motor; không dùng dây Dupont lỏng cho motor.'),
    ('Giắc pin XT30 có dây + công tắc nguồn DC', '1 bộ + 1', 'Công tắc ≥12 VDC và dòng DC ≥ dòng đỉnh thực của cả xe; mức 5 A chỉ phù hợp xe nhỏ có dòng trong giới hạn này.'),
    ('Dây đồng mềm silicone AWG20–22', '1–2 m', 'Nhánh pin/VM/motor ngắn. Chốt cỡ theo dòng thực; AWG20 ưu tiên cho đường pin.'),
    ('Dây bọc cách điện AWG26–28', '2–3 m', 'Tín hiệu / nguồn cảm biến; thêm ống co nhiệt 2–4 mm, dây rút và nhãn.'),
    ('Trụ nylon M3 + vít / đai ốc', '4–8 bộ', 'Giữ phíp và bo, chống chạm khung. Không khoan xuyên đường mạch.'),
]

def table(headings, data):
    return '<table><thead><tr>'+''.join(f'<th>{escape(x)}</th>' for x in headings)+'</tr></thead><tbody>'+''.join('<tr>'+''.join(f'<td>{escape(x)}</td>' for x in row)+'</tr>' for row in data)+'</tbody></table>'

html = '''<!doctype html><html lang="vi"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Đi dây phíp lỗ F411 — QTR-8A</title><style>
body{font:17px/1.6 "Segoe UI",Arial,sans-serif;color:#172c40;max-width:1100px;margin:36px auto;padding:0 24px;background:#fbfcfe}h1{font-size:32px;line-height:1.25}h2{margin-top:40px;font-size:25px}strong{color:#94391e}img{display:block;width:100%;height:auto}table{border-collapse:collapse;width:100%;font-size:15px}th,td{border-bottom:1px solid #ccd6df;padding:10px;text-align:left;vertical-align:top}th{background:#eaf1f6}code{background:#eaf1f6;padding:2px 5px}li{margin-bottom:9px}@media print{body{margin:0;max-width:none}h2{break-after:avoid}tr,img{break-inside:avoid}a{color:inherit}}
</style><h1>Đi dây phíp lỗ: F411 + QTR-8A + TB6612 + VL53L1X</h1>
<p>Phương án ngày 02/12/2026, theo cấu hình trong dự án. Pin 2S 7,4 V danh định, 8,4 V khi đầy; bộ hạ áp người dùng đang đặt 3,3 V (kiểm tra mã thực tế, thường là LM2596). QTR-8A giữ nguồn 3,3 V. Kích thước phíp và kiểu module chưa được xác nhận: hình bố trí là theo khối, không phải mẫu hàn từng lỗ hoặc footprint module.</p>
<h2>1. Chốt nguồn và QTR-8A</h2>
<p><b>Giữ QTR ở 3,3 V.</b> Theo Pololu, QTR-8A nhận nguồn 3,3–5 V nhưng đầu ra analog chạy từ 0 đến VCC. Bản Pololu có hai pad <b>3.3V BYPASS</b>: nối chúng khi cấp 3,3 V để tăng sáng LED. <strong>Không nối BYPASS khi cấp 5 V.</strong> Với bo tương thích/clone, đối chiếu sơ đồ hoặc nhãn đúng chức năng trước khi nối. LEDON trên bản Pololu có kéo lên nội nên để hở để LED luôn sáng. Mắt cách sàn khoảng 3 mm là điểm khởi đầu; hiệu chuẩn lại sau khi chỉnh nguồn hoặc độ cao.</p>
<p>5 V dùng được cho QTR nhưng cần hạ mức đủ cả 8 đầu ra trước ADC F411; phương án này không cần thiết cho cấu hình hiện tại. Đừng đánh giá độ sáng hồng ngoại bằng mắt thường.</p>
<ol><li>Pin (+) → công tắc S0 → điểm chia nguồn. Một nhánh đến IN+ buck, nhánh motor giữ cấu hình đang dùng. Pin (−) về điểm GND★. Nếu xe đã có cầu chì và bảo vệ pin thì giữ chúng ở đầu nguồn.</li>
<li>Chỉnh và đo buck ở <b>3,30 V trước khi cắm bo</b>. OUT+ chia riêng đến <b>chân 3V3 của F411</b>, QTR VCC, TB6612 VCC, và VIN/VCC của breakout ToF hỗ trợ 3,3 V. <strong>Không cấp 3,3 V vào chân 5V rồi trông chờ đầu ra 3V3 đúng áp.</strong> Kiểm tra board Black Pill cụ thể cho phép cấp trực tiếp rail 3V3.</li>
<li>OUT− và mọi GND chung nhau. Dây GND TB6612/motor về GND★ bằng nhánh riêng; không đi vòng qua giắc cảm biến. QTR lấy cả VCC và GND bằng nhánh ngắn riêng từ đầu ra buck; không mắc nối tiếp qua bo F411.</li>
<li>QTR cần nguồn có khả năng cấp ít nhất 100 mA. Dự trù nhánh logic ≥0,5 A thực, đo 3,3 V tại F411/QTR khi motor khởi động. Con số “3 A” trên module buck không bảo đảm khả năng liên tục thực tế.</li>
<li>TB6612 VCC dùng <b>3,3 V</b> để tương thích mức GPIO. Không nối chung VCC với VM. Nối tất cả chân GND/PGND mà module yêu cầu.</li>
<li>ToF chỉ đấu theo nhãn và tài liệu breakout thực tế. Với bản Pololu có VIN, cấp 3,3 V vào VIN; không nhầm VDD là đầu cấp tương đương VIN. Giữ XSHUT/GPIO1 mặc định khi module có kéo lên sẵn.</li>
<li>Khi đang cấp 3,3 V ngoài, <b>không đồng thời cấp nguồn USB hoặc 3,3 V từ ST-Link</b> nếu chưa xác nhận mạch cách ly. Nạp bằng SWD trên bo đang tự cấp nguồn: GND, SWDIO/PA13, SWCLK/PA14; chân Vref của probe chỉ dùng nếu thật sự là ngõ tham chiếu. Không coi chân “3.3V” trên ST-Link clone là Vref.</li></ol>
<p><b>Phạm vi nhánh motor:</b> theo yêu cầu, giữ cấu hình N20 1000 RPM và giới hạn PWM đang có trong code (MAX_PWM=182/255). Các linh kiện phụ được chốt cho nguồn logic, giảm nhiễu và kết nối cơ khí; không thiết kế lại nguồn động lực. Tụ 100 nF tại motor vẫn có trong danh sách vì giúp giảm nhiễu truyền về F411.</p>
<h2>2. Bố trí trên phíp</h2><img src="bo-tri.svg" alt="Bố trí theo khối trên mặt linh kiện"><p>Các khối không mô tả thứ tự chân module. Ướm module thật và đánh dấu chân lên phíp; chừa lối USB/SWD và chỗ tháo giắc. QTR lắp dưới đầu xe, ToF hướng về trước, không đặt mắt cảm biến úp vào phíp.</p>
<h2>3. Sơ đồ tín hiệu</h2><img src="so-do-noi-day.svg" alt="Sơ đồ nối dây theo tên chân">
<p><b>L1…L8 là vị trí cảm biến từ trái sang phải khi nhìn theo hướng xe chạy</b>, không mặc định bằng số 1…8 in trên QTR. Đánh dấu đầu trái của thanh rồi mới làm cáp. Giắc J1 đề xuất: pin 1=GND, 2=3V3, 3…10=L1…L8. Giắc J2: 1=GND, 2=3V3, 3=SCL, 4=SDA. Đây là pinout giắc tự làm; ánh xạ lại đúng nhãn trên từng module, không cắm theo thứ tự phỏng đoán.</p>
'''
html += table(['Từ', 'Đến', 'Ghi chú'], rows)
html += '''<h2>4. Những chân đã sửa trong firmware</h2><ul>
<li>SW2: PA11 → PB0. PA11/PA12 để USB; tháo cả dây SW2 cũ khỏi PA11 dù code trước đây không đọc SW2.</li>
<li>Đã khôi phục chân driver theo cấu hình gốc: AIN1=PB12, AIN2=PB15, BIN1=PB14, BIN2=PB13.</li>
<li>SDA ToF: PB5 → PB7; SCL giữ PB6. LED báo ToF: PB7 → PB5, qua điện trở 1 kΩ. RangeBus vẫn là I²C phần mềm; chưa đổi sang Wire.</li>
<li>Giữ nguyên PA8/PA9 cho PWM, PB10 cho STBY và PA7…PA0 cho thứ tự dò line. Giữ các chỉnh PID đang có của người dùng.</li>
<li>PA9 đang dùng PWM và PA10 đang dùng DIP; không dùng Serial1 mặc định trên hai chân này. PA0 nối nút KEY trên nhiều Black Pill: không bấm KEY khi dò line.</li></ul>
<h2>5. Danh sách mua linh kiện phụ</h2><p>Đây là bộ cơ bản để lắp chắc và giảm nhiễu, không phải bảo đảm miễn nhiễu trong mọi tải. Các tụ bên dưới là tụ bổ sung ở đầu tải; không thay tụ gốc của module LM2596 bằng tụ gốm tùy ý vì bộ nguồn có yêu cầu ESR riêng. Tụ hóa có cực: (+) vào nguồn, (−) vào GND. Tụ gốm không phân cực.</p>'''
html += table(['Linh kiện / thông số', 'Số lượng mua', 'Cách dùng'], bom)
html += '''<p><b>Chưa cần mua:</b> thêm buck 5 V, mạch chuyển mức I²C khi toàn bus đã là 3,3 V, tụ lớn trên từng đường ADC, hoặc diode mắc song song trực tiếp hai đầu motor đảo chiều. Để hoàn thiện bảo vệ pin, kiểm tra pack đã có BMS 2S phù hợp dòng tải chưa; nếu chưa có, chọn BMS và bộ sạc cân bằng 8,4 V theo loại cell/dòng motor. Mạch LM2596 không phải mạch sạc hoặc bảo vệ xả pin.</p>
<h2>6. Thứ tự đi dây và kiểm tra</h2><ol>
<li>Ngắt pin. Ướm phíp, module và giắc; ghi mặt linh kiện, đầu xe, pin 1, 3V3, VM và GND. Dùng phíp pad rời; nếu là stripboard có dải đồng liên thông thì phải cắt dải theo thiết kế riêng.</li>
<li>Hàn socket, giắc và trụ cố định trước. Chưa cắm F411/ToF. Đi dây nguồn và GND bằng dây đồng có tiết diện phù hợp, không dùng một cầu thiếc dài mỏng để dẫn dòng motor.</li>
<li>Hàn tụ VM 470 µF + 100 nF sát TB6612; tụ 100 nF giữa VCC/GND TB. Hàn 100 µF ở điểm chia 3V3 và gần J1, 10 µF + 100 nF ở nguồn F411/QTR, 10 µF gần ToF. Với module đã có tụ, ưu tiên thêm tại giắc nếu dây cấp dài.</li>
<li>Hàn 100 nF trực tiếp qua hai cực của từng motor, chân ngắn nhất. Xoắn từng cặp dây motor và đi dọc mép phíp, xa dây QTR. Không buộc chung chúng thành một bó dài.</li>
<li>Đi tám dây QTR song song theo PA7…PA0, cáp ngắn, có dây GND đi kèm. Không tự thêm tụ lọc vào tám tín hiệu vì có thể ảnh hưởng thời gian ổn định ADC.</li>
<li>Đi 7 tín hiệu TB, thêm 10 kΩ STBY→GND. Đi DIP: một cực mỗi switch về GPIO, cực kia về GND; thêm 10 kΩ PA10→3V3 và PB9→3V3. SW2/SW3 chưa có chức năng trong phần mềm.</li>
<li>Đi SCL/SDA ngắn, mục tiêu khoảng 10–15 cm hoặc ngắn hơn. Chỉ thêm kéo lên 4,7 kΩ về 3V3 nếu breakout thiếu kéo lên hoặc đã tính tổng điện trở. LED ngoài: PB5→1 kΩ→anode, cathode→GND.</li>
<li>Kiểm tra thông mạch từng dòng của bảng; kiểm tra không chập 3V3–GND, VM–GND, VM–3V3 và chân liền kề. Có tụ thì số đo điện trở có thể thay đổi khi tụ nạp; không kết luận chập chỉ bằng tiếng bíp thoáng qua.</li>
<li>Cấp buck khi chưa cắm bo, đo 3,30 V và đúng cực. Ngắt nguồn, cắm module, cấp lại rồi đo tại tải. SW4 OFF, kê bánh khỏi mặt bàn. Nạp firmware mới bằng cách cấp nguồn không xung đột.</li>
<li>Kiểm tra QTR trên nền trắng/vạch đen, quét đủ 8 mắt trong 3 giây hiệu chuẩn bằng SW1. LED PC13 sáng ổn định khi đạt; nháy nhanh là hiệu chuẩn lỗi. Sau khởi động phải thấy SW4 OFF rồi mới ON để cho phép motor.</li>
<li>Thử từng hướng quay khi kê bánh; nếu bánh quay ngược, ngắt nguồn và đảo hai dây motor đó hoặc sửa INVERT_LEFT/RIGHT_MOTOR. Không đảo thứ tự tám mắt để chữa sai hướng motor.</li>
<li>Thử ToF có/không vật cản trước khi cho xe chạy trên sàn. Firmware hiện tại có thể tiếp tục chạy khi ToF mất liên lạc; LED ToF chỉ báo khung đo mới, không phải liên động an toàn.</li>
<li>Thử khởi động/phanh khi theo dõi rail 3V3 và nhiệt driver/buck; đồng hồ đo chỉ phát hiện sụt chậm, oscilloscope mới thấy rõ xung nhiễu. Nếu reset khi motor chạy, rà nguồn, đường hồi GND, tụ và giắc trước khi chỉnh PID.</li></ol>
<h2>7. Tài liệu đối chiếu</h2><ul>
<li><a href="https://www.pololu.com/docs/0J12/all">Pololu QTR-8A: nguồn, BYPASS, LEDON và đầu ra analog</a></li>
<li><a href="https://www.st.com/resource/en/datasheet/stm32f411re.pdf">ST: datasheet STM32F411xC/xE, ADC và chức năng chân</a></li>
<li><a href="https://github.com/WeActStudio/WeActStudio.MiniSTM32F4x1">WeAct: tài liệu và sơ đồ Black Pill</a></li>
<li><a href="https://www.pololu.com/file/0J86/TB6612FNG.pdf">Toshiba: TB6612FNG, nguồn logic, ngưỡng tín hiệu và giới hạn dòng</a></li>
<li><a href="https://www.pololu.com/product/3415">Pololu: nguồn và mức logic của breakout VL53L1X</a></li>
<li><a href="https://www.pololu.com/docs/0J15/9">Pololu: tụ và cách đi dây giảm nhiễu motor</a></li>
<li><a href="https://www.ti.com/lit/ds/symlink/lm2596.pdf">TI: LM2596, tụ đầu ra và ESR</a></li></ul>
<p>Kiểm chứng phần mềm: arduino-cli compile với STM32 core 3.1.0, BlackPill F411CE HSE 25 MHz, thành công. Chưa thử trên robot thật và chưa đo nguồn/nhiễu. Nếu bo dùng thạch anh 8 MHz, chọn đúng biến thể khi nạp.</p></html>'''
(ROOT / 'huong-dan-di-day.html').write_text(html, encoding='utf-8')
with (ROOT / 'danh-sach-mua.csv').open('w', encoding='utf-8-sig', newline='') as f:
    w=csv.writer(f); w.writerow(['Linh kiện', 'Số lượng mua', 'Ghi chú']); w.writerows(bom)
print('Generated: bo-tri.svg, so-do-noi-day.svg, huong-dan-di-day.html, bang-noi-day.csv, danh-sach-mua.csv')
