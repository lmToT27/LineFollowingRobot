"""Build the landscape 90 x 70 mm view and complete external-component netlist.

Module terminal positions are FUNCTIONAL anchors, not claimed physical footprints.
The electrical netlist is authoritative; module silk labels must be checked on the
actual boards before soldering. Uses Python standard library only.
"""
from pathlib import Path
from html import escape
import json
import csv
import re
import sys

ROOT = Path(__file__).resolve().parent
VIZ = Path(r'C:\Users\lmToT27\.codex\visualizations\2026\12\02\01a23752-ce1d-7583-a5a2-ab580674a5fc\phip-7x9-hai-mat.html')
parts = {}
nets = []
routes = []
groups = {'power':'Nguồn', 'line':'QTR', 'driver':'TB6612', 'tof':'ToF', 'dip':'DIP', 'led':'LED'}

def part(id, label, kind, group, x, y, w, h, pins, note=''):
    parts[id] = dict(id=id, label=label, kind=kind, group=group, x=x, y=y, w=w, h=h, pins=pins, note=note)

part('U1','F411','module','power',4,20,53,23,{
    **{f'PA{7-i}':[8+5.08*i,20] for i in range(8)},
    **{p:[57,23+2.54*i] for i,p in enumerate(['PA8','PB12','PB15','PA9','PB14','PB13','PB10'])},
    'PA10':[10,43], 'PB0':[15,43], 'PB8':[20,43], 'PB6':[49,20], 'PB7':[54,20], 'PB9':[25,43], 'PB5':[53,43],
    '3V3':[35,43], 'GND':[42,43]},
    'Đặt nằm ngang trên H1/H2, mỗi hàng 20 lỗ. USB hướng cạnh trái. PA11/12 và SWD PA13/14 để dành. Các điểm chân trên hình là điểm chức năng, không phải pinout vật lý.')
part('U2','TB6612','module','driver',64,21,21,24,{
    **{p:[64,23+2.54*i] for i,p in enumerate(['PWMA','AIN1','AIN2','PWMB','BIN1','BIN2','STBY'])},
    'VM':[85,25], 'VCC':[85,38], 'GND1':[85,40], 'GND2':[85,42], 'GND3':[85,44]},
    'Nối đủ cả ba chân in GND về GND chung. GND1/GND2/GND3 là tên quy ước để phân biệt ba chân, không phải số chân IC. Cắm H3/H4 theo bo thực; AO1/AO2/BO1/BO2 nằm ngoài phần này.')
part('U3','LM2596','module','power',36,48,43,22,{'OUT+':[79,52],'OUT-':[79,65],'IN+':[36,52],'IN-':[36,65]},
    'Đặt nằm ngang dọc cạnh dài phía nguồn, IN bên trái, OUT bên phải. Vùng 43×22 mm là ước lượng; đo module thật. Chỉnh 3,30 V trước khi nối tải; giữ nguyên tụ sẵn trên buck.')
part('J1','QTR','header','line',4,3,25.4,6,{
    'GND':[5.27,9],'VCC':[7.81,9],**{f'L{i+1}':[10.35+2.54*i,9] for i in range(8)}},
    'Giắc tự làm 1×10: 1 GND, 2 3V3, 3…10 L1…L8. QTR nằm ngoài phíp ở đầu xe. L1 là mắt bên trái theo hướng xe chạy, không mặc định là số 1 in trên bo.')
part('J2','ToF','header','tof',69,3,11,6,{'GND':[70,9],'VCC':[72.54,9],'SCL':[75.08,9],'SDA':[77.62,9]},
    'Giắc 1×4 tự làm: GND, 3V3, SCL, SDA. Cảm biến ToF gá ở cạnh dài phía đầu xe cùng phía QTR, hướng thẳng về trước. Nối theo nhãn breakout thực; XSHUT/GPIO1 để mặc định nếu có kéo lên sẵn.')
part('SW1','DIP4','dip','dip',43,3,12,8,{
    **{f'S{i+1}':[44.5+i*2.54,11] for i in range(4)},
    **{f'G{i+1}':[44.5+i*2.54,3] for i in range(4)}},
    'Mỗi nút DIP có một cặp tiếp điểm độc lập. Đo thông mạch để xác định các cặp; không suy ra số chân IC DIP-8. S1 hiệu chuẩn, S4 cho phép chạy; S2/S3 dự phòng.')
part('S0','MTS-102','switch','power',18,60,13,9,{'COM':[20,66],'ON':[25,66],'NC':[30,66]},
    'Dùng chân COM và một chân ngoài để ON/OFF. Chân ngoài còn lại để hở, KHÔNG nối GND. Ướm/khoan theo chân thật và gia cố thân công tắc; vùng bố trí không phải footprint đã đo.')
part('JB','PIN 2S','header','power',4,61,10,6,{'+':[6,66],'-':[11,66]},
    'Đầu dây pin ngoài phíp. Giữ giắc pin hiện có. Điểm phân phối nguồn được ký hiệu GND★; pin 7,4 V danh định, tối đa 8,4 V.')

def cap(id, value, x, y, size, group, polarized=False, note=''):
    pins = {'+':[x-1.27,y+size/2+1],'-':[x+1.27,y+size/2+1]} if polarized else {'A':[x-2,y],'B':[x+2,y]}
    part(id,value,'electrolytic' if polarized else 'ceramic',group,x-size/2,y-size/2,size,size,pins,note)

cap('C1','470µF/25V',85,15,8,'driver',True,'Cực + về VM, cực − về GND, đặt sát driver.')
cap('C2','470µF/25V',31,50,8,'power',True,'Cực + về IN+ buck sau S0, cực − về IN−. Đặt gần đầu vào buck.')
cap('C3','100µF/16V',12,49,5,'power',True,'Cực + về 3V3 tại nhánh F411, cực − về GND.')
cap('C4','100µF/16V',33,5,5,'line',True,'Cực + về VCC của QTR, cực − về GND, gần J1.')
for id,x,y,g,desc in [('C5',87,25,'driver','Sát VM–GND TB6612'),('C6',61,27,'driver','Sát VCC–GND TB6612'),('C7',21,47,'power','Sát 3V3–GND F411'),('C8',33,12,'line','Sát VCC–GND giắc QTR'),('C9',84,5,'tof','Sát nguồn–GND giắc ToF')]:
    cap(id,'104 · 100nF',x,y,2.8,g,False,desc+'. Tụ gốm chân cắm không phân cực; giữ chân ngắn.')

for id,value,x,y,g,note in [
    ('R1','10kΩ',60,38,'driver','STBY → GND để giữ driver nghỉ khi MCU chưa điều khiển.'),
    ('R2','10kΩ',37,9,'dip','PA10/SW1 → 3V3. DIP đóng sẽ kéo PA10 xuống GND.'),
    ('R3','10kΩ',59,9,'dip','PB9/SW4 → 3V3. DIP đóng sẽ kéo PB9 xuống GND.'),
    ('R4','4,7kΩ',64,11,'tof','SCL → 3V3. Chỉ lắp nếu breakout chưa có kéo lên phù hợp.'),
    ('R5','4,7kΩ',69,14,'tof','SDA → 3V3. Chỉ lắp nếu breakout chưa có kéo lên phù hợp.'),
    ('R6','1kΩ',85,53,'led','PB5 → R6 → anode LED. Cathode LED về GND; cần một LED ngoài nếu chưa có.')]:
    part(id,value,'resistor',g,x-1,y-4,2,8,{'A':[x,y-5],'B':[x,y+5]},note)
part('D1','LED ToF','led','led',83.5,60.5,3,3,{'A':[83.73,65],'K':[86.27,65]},'Anode A từ R6; cathode K (thường chân ngắn/cạnh vát) về GND. PC13 là LED có sẵn trên F411, không cần LED ngoài thứ hai.')

shopping = [
    ('Tụ gốm 104 100 nF/50 V, chân cắm','C5…C9: dùng 5',1,'gói 10',2000,'https://banlinhkien.com/tu-gom-104-100nf-50v-10c-p6652092.html'),
    ('Tụ hóa 470 µF/25 V, 8×12 mm','C1/C2: dùng 2',1,'gói 10',5000,'https://banlinhkien.com/tu-hoa-470uf-25v-8x12mm-10c-p22441920.html'),
    ('Tụ hóa 100 µF/16 V, 5×11 mm','C3/C4: dùng 2',1,'gói 10',3000,'https://banlinhkien.com/tu-hoa-100uf-16v-5x11mm-10-chiec-p22290822.html'),
    ('Trở 10 kΩ, 1/4 W, 1%','R1…R3: dùng 3',1,'gói khoảng 50',6000,'https://banlinhkien.com/tro-vach-14w-1-10k-50c-p6650212.html'),
    ('Trở 4,7 kΩ, 1/4 W, 5%','R4/R5: dùng tối đa 2 nếu cần kéo lên ngoài',1,'gói khoảng 50',6000,'https://banlinhkien.com/tro-vach-14w-5-4.7k-50c-p6652014.html'),
    ('Trở 1 kΩ, 1/4 W, 5%','R6: dùng 1',1,'gói khoảng 50',6000,'https://banlinhkien.com/tro-vach-14w-5-1k-50c-p6653369.html'),
    ('LED đỏ 3 mm SS','D1: dùng 1, tùy chọn',1,'gói 10',2000,'https://banlinhkien.com/led-3mm-do-ss-10c-p6651444.html'),
    ('DIP switch 4 / công tắc bit 4P','SW1: dùng 1',1,'cái',3000,'https://banlinhkien.com/cong-tac-bit-4p-4-so-mau-do-p6648224.html'),
    ('Công tắc MTS-102','S0: dùng 1',1,'cái',5500,'https://banlinhkien.com/cong-tac-gat-mts102-p6652412.html'),
    ('Jump cái 2,54 mm 1×40 thẳng','H1…H4, J1/J2: cắt theo bo; có dư khi cắt',3,'thanh',2500,'https://banlinhkien.com/jump-don-cai-2.54mm-1x40p-thang-p6649654.html'),
    ('Dây 0.3 mm xanh dương, cuộn 5 m','Các đường tín hiệu',1,'cuộn',15000,'https://banlinhkien.com/day-dien-0.3mm-mau-xanh-duong-cuon-nho-5-met-p6649939.html'),
    ('Dây đôi đỏ–đen 2×0.5 mm, cuộn 5 m','Các nhánh nguồn phù hợp',1,'cuộn',28000,'https://banlinhkien.com/day-dien-doi-2x0.5mm-do-den-cuon-nho-5-met-p12118752.html'),
]
shopping_total=sum(row[2]*row[4] for row in shopping)
assert shopping_total==89000
with (ROOT/'danh-sach-mua-kem-link.csv').open('w',encoding='utf-8-sig',newline='') as f:
    w=csv.writer(f); w.writerow(['Linh kiện','Dùng trong sơ đồ','Số lượng mua','Quy cách','Đơn giá VND','Thành tiền VND','Link'])
    for title,use,qty,pack,price,url in shopping:w.writerow([title,use,qty,pack,price,qty*price,url])
    w.writerow(['TỔNG','','','','',shopping_total,'Chưa VAT và vận chuyển; không gồm module, phíp đã có hoặc vật tư cơ khí bổ sung'])

def ep(s):
    p, pin = s.split(':',1)
    assert p in parts and pin in parts[p]['pins'], s
    return parts[p]['pins'][pin]

def net(id, label, group, layer, endpoints, note=''):
    for e in endpoints: ep(e)
    nets.append(dict(id=id,label=label,group=group,layer=layer,endpoints=endpoints,note=note))

net('BAT','Pin +','power','top',['JB:+','S0:COM'])
net('VM','VBAT sau S0','power','top',['S0:ON','U3:IN+','U2:VM','C1:+','C2:+','C5:A'])
net('GND','GND chung','power','bottom',['JB:-','U3:IN-','U3:OUT-','U1:GND','U2:GND1','U2:GND2','U2:GND3','J1:GND','J2:GND','C1:-','C2:-','C3:-','C4:-','C5:B','C6:B','C7:B','C8:B','C9:B','R1:B','SW1:G1','SW1:G2','SW1:G3','SW1:G4','D1:K'])
net('V3','3V3','power','top',['U3:OUT+','U1:3V3','U2:VCC','J1:VCC','J2:VCC','C3:+','C4:+','C6:A','C7:A','C8:A','C9:A','R2:A','R3:A','R4:A','R5:A'])
for i in range(8): net(f'L{i+1}',f'L{i+1} → PA{7-i}','line','bottom',[f'J1:L{i+1}',f'U1:PA{7-i}'])
for pin, function in [('PA8','PWMA'),('PB12','AIN1'),('PB15','AIN2'),('PA9','PWMB'),('PB14','BIN1'),('PB13','BIN2')]:
    net(function,f'{pin} → {function}','driver','top',[f'U1:{pin}',f'U2:{function}'])
net('STBY','PB10 → STBY','driver','top',['U1:PB10','U2:STBY','R1:A'])
net('SCL','PB6 → SCL','tof','top',['U1:PB6','J2:SCL','R4:B'],'R4 tùy chọn theo kéo lên sẵn có trên breakout.')
net('SDA','PB7 ↔ SDA','tof','top',['U1:PB7','J2:SDA','R5:B'],'R5 tùy chọn theo kéo lên sẵn có trên breakout.')
for i,pin in enumerate(['PA10','PB0','PB8','PB9']):
    extra = ['R2:B'] if i==0 else ['R3:B'] if i==3 else []
    net(f'DIP{i+1}',f'DIP S{i+1} → {pin}','dip','bottom',[f'U1:{pin}',f'SW1:S{i+1}']+extra,'S2/S3 chưa dùng trong firmware.' if i in (1,2) else '')
net('LED_IN','PB5 → R6','led','top',['U1:PB5','R6:A'])
net('LED_A','R6 → LED A','led','top',['R6:B','D1:A'])

def route(n, a, b, points, group=None, layer=None):
    assert points[0] == ep(a) and points[-1] == ep(b), (n['id'],a,b)
    routes.append(dict(net=n['id'],label=n['label'],group=group or n['group'],layer=layer or n['layer'],a=a,b=b,points=points))

for n in nets:
    es=n['endpoints']; first=es[0]; a=ep(first)
    for j, dest in enumerate(es[1:]):
        b=ep(dest); g=parts[dest.split(':')[0]]['group']
        if n['id']=='GND':
            # The ground tree follows the long rear edge on the underside.
            pts=[a,[a[0],68],[b[0],68],b]
        elif n['id']=='V3':
            approach=max(1,min(17,b[1]-2))
            pts=[a,[62,a[1]],[62,approach],[b[0],approach],b]
        elif n['id']=='VM':
            pts=[a,[87,66],[87,b[1]],b]
        elif n['group']=='line':
            row=11+int(n['id'][1:])*.8
            pts=[a,[a[0],row],[b[0],row],b]
        elif n['group']=='driver':
            lane=58.5+list(k['id'] for k in nets if k['group']=='driver').index(n['id'])*.4
            pts=[a,[lane,a[1]],[lane,b[1]],b]
        elif n['group']=='tof':
            row=15 if n['id']=='SCL' else 13
            if dest.startswith(('R4:','R5:')):row=19
            pts=[a,[a[0],row],[b[0],row],b]
        elif n['group']=='dip':
            lane=1.2+int(n['id'][-1])*.6
            row=18+int(n['id'][-1])*.4
            pts=[a,[lane,a[1]],[lane,row],[b[0],row],b]
        else:
            pts=[a,[b[0],a[1]],b]
        route(n,first,dest,pts, g if n['id'] in ('GND','V3','VM') else None)

data=dict(width=90,height=70,groups=groups,parts=parts,nets=nets,routes=routes,
          excluded=['Motor và dây đầu ra AO/BO','Tụ gốm X7R 10 µF'],
          assumptions=['Neo chân trên hình là điểm đấu chức năng, không phải vị trí chân thật trên module.',
                       'Phíp 90 mm ngang × 70 mm dọc, đầu xe và nguồn ở hai cạnh dài đối diện; ướm bo thực trước khi hàn.',
                       'Mặt dưới được soi gương trái/phải khi lật phíp quanh cạnh dọc; đầu xe vẫn ở phía trên.'])
data['frontSensors'] = dict(qtr='QTR-8A nhìn xuống sàn',tof='VL53L1X nhìn thẳng về trước',edge='Cùng cạnh dài 90 mm phía đầu xe')
(ROOT/'netlist.json').write_text(json.dumps(data,ensure_ascii=False,indent=2),encoding='utf-8')

# No physical pin may be assigned to different electrical nets.
seen={}
for n in nets:
    for e in n['endpoints']:
        assert e not in seen, (e,seen[e],n['id'])
        seen[e]=n['id']
assert not any('10µF' in p['label'] for p in parts.values())
assert sum(p['kind']=='ceramic' for p in parts.values())==5
assert sum(p['kind']=='electrolytic' for p in parts.values())==4
assert sum(p['kind']=='resistor' for p in parts.values())==6

template=(ROOT/'bo-tri.template.html').read_text(encoding='utf-8')
assert template.count('__CIRCUIT_DATA__')==1
VIZ.parent.mkdir(parents=True,exist_ok=True)
if '--no-inline' not in sys.argv:
    VIZ.write_text(template.replace('__CIRCUIT_DATA__',json.dumps(data,ensure_ascii=False)),encoding='utf-8')

with (ROOT/'bang-noi-day.csv').open('w',encoding='utf-8-sig',newline='') as f:
    w=csv.writer(f); w.writerow(['Net','Mặt','Các điểm cùng nối điện','Ghi chú'])
    for n in nets: w.writerow([n['label'],'Trên' if n['layer']=='top' else 'Dưới',' ↔ '.join(n['endpoints']),n['note']])

# Two printable schematic sheets. Named nodes are explicit electrical nets.
W=1600
def txt(x,y,s,size=22,color='#183047',weight=400):
    return f'<text x="{x}" y="{y}" font-family="Segoe UI,Arial,sans-serif" font-size="{size}" fill="{color}" font-weight="{weight}">{escape(s)}</text>'
def line(x1,y1,x2,y2,color='#294b67',width=2):
    return f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" stroke="{color}" stroke-width="{width}"/>'
def rect(x,y,w,h):
    return f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="5" fill="white" stroke="#6b8193" stroke-width="2"/>'
def heading(title,subtitle):
    return txt(40,48,title,32,weight=600)+txt(40,82,subtitle,20)
def save(name,body,h):
    (ROOT/name).write_text(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{h}" viewBox="0 0 {W} {h}"><rect width="100%" height="100%" fill="#fbfcfe"/>'+body+'</svg>',encoding='utf-8')

s=heading('1 / 2 · NGUỒN VÀ TOÀN BỘ TỤ NGOÀI MODULE','Các nhãn giống nhau nối cùng một net. Tụ C1…C4 có cực; C5…C9 không phân cực. Không có tụ 10 µF X7R.')
s+=rect(40,130,200,155)+txt(60,165,'JB · Pin 2S',25,weight=600)+txt(60,208,'+ pin → S0 COM')+txt(60,245,'− pin → GND★')
s+=rect(315,130,330,155)+txt(335,165,'S0 · MTS-102',25,weight=600)+txt(335,208,'COM ↔ ON khi bật')+txt(335,245,'Chân ngoài còn lại: để hở')
s+=line(240,210,315,210,'#b44524',4)
s+=rect(750,130,390,195)+txt(770,165,'U3 · LM2596',25,weight=600)+txt(770,205,'IN+ ← VBAT sau S0')+txt(770,240,'IN− / OUT− → GND★')+txt(770,280,'OUT+ → 3V3, chỉnh 3,30 V')
s+=line(645,210,750,210,'#b44524',4)+txt(660,194,'VBAT',18,'#b44524')
s+=rect(1210,130,350,195)+txt(1230,165,'Phân phối 3V3',25,weight=600)+txt(1230,205,'U1 chân 3V3; U2 VCC')+txt(1230,240,'J1 VCC; J2 nguồn 3,3 V')+txt(1230,280,'GND tất cả → GND★')
s+=line(1140,280,1210,280,'#087a62',4)
s+=txt(40,375,'C1 / C2 · 470 µF / 25 V',26,weight=600)
for k,id in enumerate(['C1','C2']):
    x=40+k*770; s+=rect(x,405,730,130)+txt(x+20,440,id+' · '+parts[id]['label'],24,weight=600)
    s+=txt(x+20,478,('VBAT / VM → (+) C1 (−) → GND' if id=='C1' else 'VBAT / U3 IN+ → (+) C2 (−) → GND'))
    s+=txt(x+20,512,'Sát chân cấp nguồn TB6612' if id=='C1' else 'Sát đầu vào LM2596',20)
s+=txt(40,585,'C3 / C4 · 100 µF / 16 V',26,weight=600)
for k,id in enumerate(['C3','C4']):
    x=40+k*770; s+=rect(x,615,730,130)+txt(x+20,650,id+' · '+parts[id]['label'],24,weight=600)
    s+=txt(x+20,688,'3V3 → (+) '+id+' (−) → GND')
    s+=txt(x+20,722,'Gần chân 3V3 F411' if id=='C3' else 'Gần nguồn của QTR / J1',20)
s+=txt(40,795,'C5…C9 · Tụ gốm 104 = 100 nF / 50 V, chân cắm',26,weight=600)
cer=[('C5','U2 TB6612','VM','VBAT'),('C6','U2 TB6612','VCC','3V3'),('C7','U1 F411','3V3','3V3'),('C8','J1 / QTR','VCC','3V3'),('C9','J2 / ToF','nguồn','3V3')]
for i,(id,device,pin,rail) in enumerate(cer):
    y=840+i*78;s+=txt(60,y,id,23,weight=600)+txt(150,y,rail,22,'#087a62' if rail=='3V3' else '#b44524')
    s+=line(270,y-8,420,y-8)+line(420,y-26,420,y+10)+line(435,y-26,435,y+10)+line(435,y-8,580,y-8)
    s+=txt(600,y,'GND')+txt(770,y,'Đặt sát '+pin+'–GND của '+device,21)
s+=txt(40,1255,'TB6612: VM ← VBAT sau công tắc; VCC ← 3V3. Nối đủ cả 3 chân GND1 / GND2 / GND3 về GND chung.',21)
s+=txt(40,1290,'QTR: VCC = 3,3 V; nối 3.3V BYPASS đúng nhãn. LEDON để mặc định bật trên bo Pololu.',21)
s+=txt(40,1325,'ToF: J2 nguồn → VIN/VCC hỗ trợ 3,3 V trên breakout thực; không nhầm chân VDD với VIN.',21)
s+=txt(40,1360,'Chân F411 5V/VBAT, USB và chân không dùng: không nối nguồn ngoài trong phương án cấp trực tiếp 3V3 này.',21)
s+=txt(40,1395,'Khi cấp 3V3 ngoài: tránh đồng thời cấp USB hoặc đầu 3V3 của probe. Giữ tụ sẵn trên các module.',21)
s+=txt(40,1430,'H1/H2: socket F411, 2×20. H3/H4: socket TB theo module. J1: 10 chân QTR; J2: 4 chân ToF.',21)
save('01-nguon-va-tu.svg',s,1470)

s=heading('2 / 2 · TÍN HIỆU, DIP, ĐIỆN TRỞ VÀ LED','Sơ đồ theo tên chân, không phải vị trí chân thật của module. Các net 3V3 / GND / VBAT xem tờ 1.')
s+=rect(40,130,350,380)+txt(60,165,'J1 → QTR-8A',25,weight=600)
s+=rect(560,130,370,690)+txt(580,165,'U1 · F411',25,weight=600)
s+=rect(1110,130,450,380)+txt(1130,165,'U2 · TB6612FNG',25,weight=600)
for i in range(8):
    y=210+i*36;s+=txt(60,y,f'J1.{i+3} · L{i+1}',21)+line(390,y-8,560,y-8,'#087a62',3)+txt(580,y,f'PA{7-i}',21)
for i,(pin,fun) in enumerate([('PA8','PWMA'),('PB12','AIN1'),('PB15','AIN2'),('PA9','PWMB'),('PB14','BIN1'),('PB13','BIN2'),('PB10','STBY')]):
    y=210+i*36;s+=txt(835,y,pin,21)+line(930,y-8,1110,y-8,'#1664b4',3)+txt(1130,y,fun,21)
s+=txt(1130,485,'AO1/AO2/BO1/BO2: bỏ phần motor.',20)
s+=rect(40,565,430,255)+txt(60,600,'SW1 · DIP switch 4',25,weight=600)
for i,pin in enumerate(['PA10','PB0','PB8','PB9']):
    y=643+i*38;s+=txt(60,y,f'S{i+1}: {pin} ── công tắc ── GND',20)
s+=txt(580,570,'PB6 → SCL',22)+txt(580,610,'PB7 ↔ SDA',22)+txt(580,665,'PB5 → R6 → LED',22)+txt(580,720,'PC13: LED sẵn trên bo',21)
s+=rect(1110,565,450,255)+txt(1130,600,'J2 → VL53L1X',25,weight=600)+txt(1130,643,'J2.1 GND; J2.2 3V3',22)+txt(1130,685,'J2.3 SCL ← PB6',22)+txt(1130,727,'J2.4 SDA ↔ PB7',22)+txt(1130,780,'XSHUT / GPIO1: giữ mặc định (*)',20)
s+=line(930,562,1010,562,'#7754a4',3)+line(1010,562,1010,677,'#7754a4',3)+line(1010,677,1110,677,'#7754a4',3)
s+=line(930,602,985,602,'#7754a4',3)+line(985,602,985,719,'#7754a4',3)+line(985,719,1110,719,'#7754a4',3)
s+=txt(40,875,'TOÀN BỘ ĐIỆN TRỞ NGOÀI MODULE · 1/4 W',26,weight=600)
res=[('R1','10 kΩ','PB10 / STBY','GND','Giữ STBY thấp khi khởi động'),('R2','10 kΩ','3V3','PA10 / DIP S1','Kéo lên cho hiệu chuẩn'),('R3','10 kΩ','3V3','PB9 / DIP S4','Kéo lên cho cho phép chạy'),('R4','4,7 kΩ','3V3','PB6 / SCL','Chỉ lắp nếu cần kéo lên ngoài'),('R5','4,7 kΩ','3V3','PB7 / SDA','Chỉ lắp nếu cần kéo lên ngoài'),('R6','1 kΩ','PB5','LED D1 anode A','Cathode K của LED → GND')]
for i,(id,val,a,b,desc) in enumerate(res):
    y=925+i*74;s+=txt(45,y,id+' '+val,22,weight=600)+txt(240,y,a,21)
    s+=line(445,y-8,475,y-8)+f'<rect x="475" y="{y-19}" width="95" height="22" fill="white" stroke="#294b67" stroke-width="2"/>'+line(570,y-8,620,y-8)
    s+=txt(640,y,b,21)+txt(1020,y,desc,20)
s+=txt(40,1410,'D1: LED rời 3 mm nếu dùng báo ToF PB5; LED PC13 đã có sẵn trên F411. Không cần điện trở ngoài cho PC13.',21)
s+=txt(40,1445,'DIP S1 và S4 có kéo lên; S2/S3 là dự phòng trong code hiện tại. Đo cặp tiếp điểm của DIP trước khi đấu.',21)
s+=txt(40,1480,'(*) Nếu breakout không có kéo lên XSHUT sẵn, phải xử lý theo tài liệu breakout trước khi dùng.',21)
s+=txt(40,1515,'R4/R5 không tự động lắp thêm khi module đã có kéo lên; kiểm tra điện trở kéo lên và mức bus 3,3 V.',21)
s+=txt(40,1550,'QTR L1…L8 là trái → phải theo hướng xe chạy. Nhãn số trên QTR có thể ngược, tùy chiều lắp.',21)
save('02-tin-hieu-dip-dien-tro.svg',s,1590)

def table(headers,rows):
    return '<table><thead><tr>'+''.join('<th>'+escape(h)+'</th>' for h in headers)+'</tr></thead><tbody>'+''.join('<tr>'+''.join('<td>'+escape(str(c))+'</td>' for c in row)+'</tr>' for row in rows)+'</tbody></table>'
body='''<!doctype html><html lang="vi"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Sơ đồ đầy đủ phíp 7×9 hai mặt</title><style>
body{font:17px/1.65 "Segoe UI",Arial,sans-serif;max-width:1200px;margin:30px auto;padding:0 22px;color:#193047;background:#fbfcfe}h1{font-size:30px}h2{font-size:24px;margin-top:35px}img{width:100%;height:auto}table{border-collapse:collapse;width:100%;font-size:14px}th,td{padding:9px;border-bottom:1px solid #cbd6de;text-align:left;vertical-align:top}th{background:#eaf0f5}strong{color:#983f22}.scroll{overflow-x:auto}@media print{h2{break-after:avoid}img,tr{break-inside:avoid}}
</style><h1>Phíp 7×9 cm — đi dây hai mặt, đầy đủ linh kiện ngoài module</h1>
<p>Bản ngày 02/12/2026, thay cho bố trí 9×12 trước đó. Đã loại motor, dây đầu ra AO/BO và tụ gốm X7R 10 µF. Giữ tụ gốm 104 chân cắm. Giữ firmware hiện tại; không đổi chân thêm trong bước này.</p>
<p><strong>Phạm vi chính xác:</strong> sơ đồ điện dưới đây là theo tên chân; các điểm chân trong hình bố trí là neo chức năng. Không dùng hình bố trí để đếm vị trí chân trên bo hoặc hàn mù từng lỗ. Chưa có ảnh, kích thước và phiên bản TB6612/ToF thực, nên phải ướm socket/module và đối chiếu nhãn trước khi hàn. LM2596 xoay dọc cạnh phải; nếu bo lớn hơn vùng dự trù thì cần đặt lệch ra mép hoặc gá ngoài.</p>
<h2>1. Phân chia hai mặt</h2><ul><li><b>Mặt trên:</b> linh kiện và socket; dây VBAT/3V3 có vỏ; dây nhảy F411–TB6612, I²C và LED.</li><li><b>Mặt dưới:</b> đường hồi GND, tám dây QTR, dây DIP và các cầu ngắn. Chừa khe cho chân socket, dùng ống cách điện tại chỗ đi qua chân khác.</li><li>Lật quanh cạnh dọc: mặt dưới đảo trái/phải, đầu xe vẫn ở trên. Đánh dấu góc A trên cả hai mặt. Không chép nguyên vị trí trái/phải của mặt trên sang mặt hàn.</li><li>Mỗi dây đi qua mặt đối diện phải kết thúc ở pad/điểm hàn thật và được đo thông mạch. Điểm giao nhau trên hình không có nghĩa là nối điện. Chỉ các điểm trong cùng net ở bảng dưới được nối chung.</li></ul>
<h2>2. Sơ đồ nguồn và tụ</h2><img src="01-nguon-va-tu.svg" alt="Nguồn và toàn bộ chín tụ ngoài module">
<h2>3. Sơ đồ tín hiệu và điện trở</h2><img src="02-tin-hieu-dip-dien-tro.svg" alt="QTR, TB6612, ToF, DIP, sáu điện trở và LED">
<h2>4. Linh kiện đặt lên phíp và ở ngoài phíp</h2>'''
partrows=[(p['id'],p['label'],p['note']) for p in parts.values()]
body+=table(['Mã','Linh kiện','Cách lắp / lưu ý'],partrows)
body+='''<p>Socket: H1/H2 cho F411 (hai hàng 20); H3/H4 cho hai hàng TB6612 theo bo thực. J1 và J2 có thể cắt từ jump cái 2,54 mm. Buck thường có pad bắt dây thay vì chân jump: hàn dây ngắn và dùng trụ/vít giữ bo. Không dựa vào dây hàn để giữ trọng lượng buck.</p>
<p>DIP4 không có chân GND chung sẵn: nối chung bốn chân cùng phía sau khi đo đúng cặp tiếp điểm. Trên QTR Pololu, nối hai pad 3.3V BYPASS khi VCC=3,3 V; LEDON có kéo lên nội nên có thể để hở. Pin (+) qua COM và một chân ngoài của MTS-102; chân ngoài còn lại để hở.</p>
<h2>5. Bảng các net — đầy đủ mọi điểm nối</h2><p>Các điểm cùng một dòng phải thông nhau. Những net khác nhau phải được cách ly, trừ các đường dẫn nội bộ vốn có trong linh kiện/module. Tên chân A/B của tụ gốm và điện trở chỉ để phân biệt hai đầu, không mang cực tính.</p><div class="scroll">'''
body+=table(['Net','Mặt dây chính','Các điểm cùng net','Lưu ý'],[(n['label'],'Trên' if n['layer']=='top' else 'Dưới',' ↔ '.join(n['endpoints']),n['note']) for n in nets])
body+='''</div><h2>6. Thứ tự lắp</h2><ol><li>Ướm module, socket, công tắc, tụ và đầu dây trên phíp 70×90; đánh dấu A, đầu xe và pin 1 của giắc tự làm. Chừa lối cắm USB/SWD và không để công tắc cản đầu USB.</li><li>Hàn socket và giắc trước; kiểm tra hàng chân song song. Không cắm module khi đi dây. Tụ hóa: vạch trên thân thường đánh dấu cực âm; xác nhận cực trước khi hàn.</li><li>Đi GND ở mặt dưới và hai nguồn VBAT/3V3 ở mặt trên. Dây nguồn pin/VM có tiết diện phù hợp; đường hồi driver về GND★ riêng, không chạy qua mass giắc QTR.</li><li>Lắp C1/C2 470 µF, C3/C4 100 µF và C5…C9 104, sát đầu cấp tương ứng. Giữ các tụ đã có trên LM2596 và module.</li><li>Đi bó QTR ở mặt dưới theo L1→PA7 … L8→PA0; giữ bó này xa cuộn cảm buck và nguồn VM. Sau đó đi DIP.</li><li>Đi dây TB6612/I²C/LED mặt trên, lắp R1…R3 và R6. R4/R5 chỉ lắp nếu đã xác nhận cần kéo lên ngoài. D1 cần một LED rời; nếu chưa mua LED thì để hở nhánh PB5/R6, không nối tắt điện trở.</li><li>Đo từng dòng netlist, kiểm tra chập nguồn và các chân liền kề. Nối jumper BYPASS trên đúng bo QTR 3,3 V; xác nhận XSHUT của breakout ToF đang ở mức cho phép.</li><li>Chỉnh buck 3,30 V khi chưa cắm F411. Ngắt nguồn, cắm các module, cấp lại, đo tại F411/QTR/ToF. Vì cấp 3V3 trực tiếp nên không đồng thời cấp USB hoặc nguồn 3V3 từ ST-Link khi chưa có cách ly nguồn phù hợp.</li><li>SW4 OFF lúc khởi động, hiệu chuẩn QTR bằng SW1. Thử LED, DIP và ToF; motor và dây ra của driver nằm ngoài bản này.</li></ol>
<h2>7. Vật tư thực dùng</h2><p>2 tụ hóa 470 µF/25 V; 2 tụ hóa 100 µF/16 V; 5 tụ gốm 104/50 V; 3 trở 10 kΩ; tối đa 2 trở 4,7 kΩ; 1 trở 1 kΩ; 1 LED ngoài tùy chọn; 1 DIP4; 1 MTS-102; jump cái từ 3 thanh 1×40 đã tính mua. Không dùng tụ gốm 10 µF X7R và không dùng hai tụ tại motor trong bản này.</p>
<p>Tụ hóa được shop xác nhận trị số/điện áp; không có bằng chứng ESR/105°C nên bản này không gán các thông số đó. Dây 0.3 mm theo tên shop cho tín hiệu; dây đỏ–đen 0.5 mm cho nhánh nguồn phù hợp. Không quy đổi sang AWG hoặc mm² khi shop chưa ghi rõ.</p>
<h2>8. Đối chiếu</h2><ul><li><a href="https://www.pololu.com/docs/0J12/all">QTR-8A: nguồn, BYPASS, LEDON</a></li><li><a href="https://www.pololu.com/file/0J86/TB6612FNG.pdf">Toshiba: nguồn và tín hiệu TB6612</a></li><li><a href="https://www.pololu.com/product/3415">VL53L1X carrier: VIN và các chân I²C</a></li></ul>
<p>Đã kiểm tra netlist không gán một chân vào hai net khác nhau, đủ tất cả đầu của chín tụ và sáu điện trở. Đây là kiểm tra thiết kế; chưa hàn và chưa đo robot thật.</p></html>'''
layout='<p><a href="bo-tri-mat-tren.svg">Mở lớn mặt trên</a> · <a href="bo-tri-mat-duoi.svg">Mở lớn mặt dưới</a> · <a href="xem-bo-tri.html">Chuyển mặt và lọc nhóm dây</a></p><img src="bo-tri-mat-tren.svg" alt="Bố trí mặt trên"><img src="bo-tri-mat-duoi.svg" alt="Bố trí mặt dưới đã soi gương">'
body=body.replace('<h2>2. Sơ đồ nguồn và tụ</h2>',layout+'<h2>2. Sơ đồ nguồn và tụ</h2>')
body=body.replace('LM2596 xoay dọc cạnh phải','LM2596 đặt nằm ngang sát cạnh dài phía nguồn')
body=body.replace('phíp 70×90','phíp 90 mm ngang × 70 mm dọc')
body=body.replace('<h2>1. Phân chia hai mặt</h2>', '<h2>1. Phân chia hai mặt</h2><p>Bố trí nằm ngang: cạnh trên dài 90 mm là đầu xe; cạnh dưới dài 90 mm đặt nguồn và công tắc. U1=F411, U2=TB6612, U3=LM2596; J1=giắc QTR, J2=giắc ToF. U là mã bo/module, J là mã đầu nối; các số là số thứ tự.</p>')
body=body.replace('cạnh dưới dài 90 mm đặt nguồn và công tắc.', 'cạnh dưới dài 90 mm đặt nguồn và công tắc. QTR và ToF cùng gá phía cạnh trên: QTR nhìn xuống sàn, ToF nhìn thẳng về trước; giắc J1/J2 dẫn đến các cảm biến này. Kích thước gá cảm biến cần theo khung xe và module thực.')
shop='<h2>9. Danh sách mua kèm link</h2><p>Ngày đối chiếu 02/12/2026. Giá theo gói bán, chưa VAT/phí giao hàng. F411, TB6612, LM2596, QTR, ToF và phíp 7×9 đã có nên không tính mua lại. Không có motor và tụ X7R 10 µF trong danh sách.</p><table><thead><tr><th>Linh kiện / link</th><th>Dùng</th><th>Mua</th><th>Thành tiền</th></tr></thead><tbody>'
for title,use,qty,pack,price,url in shopping:
    shop+=f'<tr><td><a href="{escape(url)}">{escape(title)}</a></td><td>{escape(use)}</td><td>{qty} {escape(pack)}</td><td>{qty*price:,}đ</td></tr>'
shop+='</tbody></table><p><b>Tổng 89.000đ</b>, đã gồm gói LED đỏ D1 2.000đ. Nếu đã có LED hoặc bỏ nhánh báo ngoài thì giữ tổng 87.000đ. Nếu đã xác nhận module có kéo lên I²C phù hợp và bỏ mua gói trở 4,7 kΩ thì trừ thêm 6.000đ.</p><p>Danh sách này là linh kiện điện của sơ đồ. Dùng trụ/vít, ống co nhiệt hoặc vật liệu cố định sẵn có; nếu chưa có thì cần mua thêm và chưa nằm trong tổng trên. Cụm socket TB6612 cắm tháo được; LM2596 giữ bằng trụ/vít, không giữ bo chỉ bằng dây nguồn.</p>'
body=body.replace('</html>',shop+'</html>')
(ROOT/'huong-dan-7x9-hai-mat.html').write_text(body,encoding='utf-8')
print(f'{len(parts)} parts, {len(nets)} nets, {len(routes)} routed branches. All endpoints validated.')
print(VIZ)
