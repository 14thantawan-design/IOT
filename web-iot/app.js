/* ==========================================
   Smart Greenhouse - JavaScript
   RMUTI KKC
   ========================================== */

// === ตั้งค่า Firebase ===
firebase.initializeApp({                                                        // เริ่มต้น Firebase app
    apiKey: "AIzaSyDYLhhNmcIPVgNeX_LzwfKpTrbEadX02Ak",                          // API key สำหรับเข้าถึง Firebase
    databaseURL: "https://smart-iot-4d506-default-rtdb.asia-southeast1.firebasedatabase.app/"  // URL ของ Realtime Database
});
const db = firebase.database();                                                 // สร้างตัวแปร db เพื่อเข้าถึงฐานข้อมูล

// === ตัวแปรหลัก ===
let historyData = [];                                                           // เก็บข้อมูลประวัติทั้งหมดจาก Firebase
let timeRange = '15m';                                                          // ช่วงเวลาที่เลือกแสดงในกราฟ (ค่าเริ่มต้น 15 นาที)
let chart = null;                                                               // ตัวแปรเก็บ Chart.js instance

// === ตั้งค่า Login (แก้ไขได้ที่นี่) ===
const USERNAME = "admin";                                                       // ชื่อผู้ใช้สำหรับ login
const PASSWORD = "12345";                                                       // รหัสผ่านสำหรับ login

// ==========================================
// ส่วนที่ 1: ระบบ Login/Logout
// ==========================================

function doLogin() {                                                            // ฟังก์ชันเข้าสู่ระบบ
    const user = document.getElementById('in-user').value;                      // ดึงค่า username จากช่อง input
    const pass = document.getElementById('in-pass').value;                      // ดึงค่า password จากช่อง input
    
    if (user === USERNAME && pass === PASSWORD) {                               // ถ้า username และ password ถูกต้อง
        document.getElementById('login-err').classList.add('hidden');           // ซ่อนข้อความ error
        document.getElementById('login-ui').classList.add('opacity-0');         // ทำให้หน้า login โปร่งใส (fade out)
        
        setTimeout(() => {                                                      // หลังจาก 700ms (รอ animation เสร็จ)
            document.getElementById('login-ui').style.display = 'none';         // ซ่อนหน้า login
            document.getElementById('dashboard-ui').classList.remove('hidden'); // แสดงหน้า dashboard
            setTimeout(() => document.getElementById('dashboard-ui').classList.remove('opacity-0'), 50);  // fade in dashboard
        }, 700);
        
        document.getElementById('in-user').value = "";                          // ล้างค่าในช่อง username
        document.getElementById('in-pass').value = "";                          // ล้างค่าในช่อง password
    } else {                                                                    // ถ้า username หรือ password ไม่ถูกต้อง
        document.getElementById('login-err').classList.remove('hidden');        // แสดงข้อความ error
    }
}

function doLogout() {                                                           // ฟังก์ชันออกจากระบบ
    document.getElementById('dashboard-ui').classList.add('opacity-0');         // ทำให้ dashboard โปร่งใส (fade out)
    setTimeout(() => {                                                          // หลังจาก 700ms
        document.getElementById('dashboard-ui').classList.add('hidden');        // ซ่อนหน้า dashboard
        document.getElementById('login-ui').style.display = 'flex';             // แสดงหน้า login
        setTimeout(() => document.getElementById('login-ui').classList.remove('opacity-0'), 50);  // fade in login
    }, 700);
}

// ==========================================
// ส่วนที่ 2: กราฟแสดงข้อมูล
// ==========================================

function initChart() {                                                          // ฟังก์ชันสร้างกราฟ Chart.js
    const ctx = document.getElementById('sensorChart').getContext('2d');        // ดึง canvas element และสร้าง 2D context
    chart = new Chart(ctx, {                                                    // สร้างกราฟใหม่
        type: 'line',                                                           // ประเภทกราฟเส้น
        data: {
            labels: [],                                                         // label แกน X (เวลา) - เริ่มต้นว่าง
            datasets: [
                { label: 'อุณหภูมิ (°C)', borderColor: '#fbbf24', backgroundColor: '#fbbf24', data: [], borderWidth: 3, tension: 0, fill: false, pointRadius: 5 },  // ชุดข้อมูลอุณหภูมิ (สีเหลือง)
                { label: 'ความชื้น (%)', borderColor: '#0ea5e9', backgroundColor: '#0ea5e9', data: [], borderWidth: 3, tension: 0, fill: false, pointRadius: 5 }   // ชุดข้อมูลความชื้น (สีฟ้า)
            ]
        },
        options: {
            responsive: true,                                                   // ปรับขนาดตามหน้าจอ
            maintainAspectRatio: false,                                         // ไม่รักษาสัดส่วน (ยืดหยุ่นได้)
            plugins: { legend: { labels: { color: '#cbd5e1', font: { family: 'Kanit' } } } },  // ตั้งค่าสี/ฟอนต์ของ legend
            scales: {
                x: { ticks: { color: '#64748b', font: { family: 'Kanit' } }, grid: { color: 'rgba(255,255,255,0.05)' } },  // ตั้งค่าแกน X
                y: { min: 0, ticks: { color: '#64748b', font: { family: 'Kanit' } }, grid: { color: 'rgba(255,255,255,0.05)' } }  // ตั้งค่าแกน Y (เริ่มที่ 0)
            }   
        }
    });
}

// ==========================================
// ส่วนที่ 3: เปลี่ยนช่วงเวลากราฟ
// ==========================================

function setTimeRange(range) {                                                  // ฟังก์ชันเปลี่ยนช่วงเวลาที่แสดงในกราฟ (รับค่า '5m', '15m', '1h', '24h', 'all')
    timeRange = range;                                                          // บันทึกช่วงเวลาที่เลือกไว้ในตัวแปร
    
    // อัปเดตปุ่ม
    document.querySelectorAll('.time-btn').forEach(btn => {                     // วนลูปปุ่มทั้งหมด
        btn.classList.remove('bg-indigo-500', 'text-white');                    // ลบ style ปุ่มที่ active ออก
        btn.classList.add('bg-slate-800', 'text-slate-400');                    // ใส่ style ปุ่มปกติ
    });
    document.getElementById('btn-' + range).classList.remove('bg-slate-800', 'text-slate-400');  // ลบ style ปกติจากปุ่มที่เลือก
    document.getElementById('btn-' + range).classList.add('bg-indigo-500', 'text-white');        // ใส่ style active ให้ปุ่มที่เลือก
    
    renderHistory();                                                            // เรียกฟังก์ชัน render ข้อมูลใหม่ตามช่วงเวลาที่เลือก
}

// ==========================================
// ส่วนที่ 4: ดึงข้อมูล Realtime จาก Firebase
// ==========================================

function startRealtimeListener() {                                              // ฟังก์ชันเริ่มฟังข้อมูล realtime จาก Firebase
    db.ref('greenhouse/realtime').on('value', snapshot => {                     // เมื่อข้อมูลที่ path 'greenhouse/realtime' เปลี่ยนแปลง
        const d = snapshot.val();                                               // ดึงค่าข้อมูลทั้งหมด
        if (!d) return;                                                         // ถ้าไม่มีข้อมูลให้หยุดทำงาน

        // อัปเดตค่า Soil
        if (d.soil === -999) {                                                  // ถ้าค่า soil เป็น -999 แสดงว่าเซนเซอร์มีปัญหา
            setDisplay('soil', 'ERR', '--%', "⚠️ สายเซนเซอร์หลุด!", true);      // แสดงข้อความ error
        } else {
            const pct = clamp(Math.round((d.soil / 4095) * 100));               // คำนวณเปอร์เซ็นต์จากค่า ADC (0-4095)
            setDisplay('soil', d.soil, pct + '%', d.soil > 2500 ? "วิกฤตดินแห้ง ➜ ระบบสั่งจ่ายน้ำ" : "สภาวะดินชุ่มชื้นเหมาะสม", d.soil > 2500);  // แสดงค่าและข้อความแจ้งเตือน
            setCircle('soil', pct, '#3b82f6');                                  // อัปเดตวงกลมเซนเซอร์ (สีน้ำเงิน)
        }

        // อัปเดตค่า Light
        if (d.light === -999) {                                                 // ถ้าค่า light เป็น -999 แสดงว่าเซนเซอร์มีปัญหา
            setDisplay('light', 'ERR', '--%', "⚠️ สายเซนเซอร์หลุด!", true);
        } else {
            const pct = clamp(Math.round((d.light / 4095) * 100));              // คำนวณเปอร์เซ็นต์
            setDisplay('light', d.light, pct + '%', d.light > 2000 ? "สภาวะแสงน้อย ➜ เปิดระบบไฟเสริม" : "ระดับแสงธรรมชาติเหมาะสม", d.light > 2000);
            setCircle('light', pct, '#f59e0b');                                 // อัปเดตวงกลมเซนเซอร์ (สีส้ม)
        }

        // อัปเดตค่า Temp & Humi
        if (d.temp === -999) {                                                  // ถ้าค่า temp เป็น -999 แสดงว่า DHT sensor มีปัญหา
            setDisplay('temp', 'ERR', '--%', "⚠️ โมดูล DHT ขัดข้อง!", true);
            setDisplay('humi', 'ERR', '--%', "⚠️ โมดูล DHT ขัดข้อง!", true);
        } else {
            const pctT = clamp(Math.round((d.temp / 50) * 100));                // คำนวณเปอร์เซ็นต์อุณหภูมิ (สูงสุด 50°C)
            const pctH = clamp(Math.round(d.humi));                             // ความชื้นเป็นเปอร์เซ็นต์อยู่แล้ว
            setDisplay('temp', parseFloat(d.temp).toFixed(1), pctT + '%', d.temp > 28 ? "อุณหภูมิเกินพิกัด ➜ เดินพัดลมระบายความร้อน" : "ระดับอุณหภูมิอยู่ในเกณฑ์ปกติ", d.temp > 28);
            setDisplay('humi', parseFloat(d.humi).toFixed(1), pctH + '%', "สภาวะความชื้นสัมพัทธ์อากาศปกติ", false);
            setCircle('temp', pctT, '#f43f5e');                                 // อัปเดตวงกลมอุณหภูมิ (สีแดง)
            setCircle('humi', pctH, '#06b6d4');                                 // อัปเดตวงกลมความชื้น (สีฟ้า)
        }

        // อัปเดตโหมด Auto/Manual
        const mode = document.getElementById('sys-mode');                       // ดึง element แสดงโหมด
        if (d.mode === "Override") {                                            // ถ้าเป็นโหมด Manual
            mode.innerHTML = "<i class='fas fa-hand-paper mr-1'></i> โหมด: ควบคุมเอง (MANUAL)";
            mode.className = "text-[10px] font-black px-4 py-1.5 rounded-full bg-rose-500/10 text-rose-400 border border-rose-500/20 uppercase tracking-widest";  // ใส่ style สีแดง
        } else {                                                                // ถ้าเป็นโหมด Auto
            mode.innerHTML = "<i class='fas fa-robot mr-1'></i> โหมด: อัตโนมัติ (AUTO)";
            mode.className = "text-[10px] font-black px-4 py-1.5 rounded-full bg-emerald-500/10 text-emerald-400 border border-emerald-500/20 uppercase tracking-widest";  // ใส่ style สีเขียว
        }
    });
}

// ==========================================
// ส่วนที่ 5: ดึงข้อมูลประวัติ
// ==========================================

function startHistoryListener() {                                               // ฟังก์ชันเริ่มฟังข้อมูลประวัติจาก Firebase
    db.ref('greenhouse/history_log').on('value', snapshot => {                  // เมื่อข้อมูลที่ path 'greenhouse/history_log' เปลี่ยนแปลง
        // ล้างถ้าเกิน 200 รายการ
        if (snapshot.numChildren() >= 200) {                                    // ถ้ามีข้อมูลเกิน 200 รายการ
            db.ref('greenhouse/history_log').remove();                          // ลบข้อมูลทั้งหมดออก (ป้องกัน DB เต็ม)
            return;                                                             // หยุดทำงาน
        }
        
        historyData = [];                                                       // ล้าง array ข้อมูลประวัติ
        snapshot.forEach(child => historyData.push({ id: child.key, ...child.val() }));  // วนลูปเพิ่มข้อมูลแต่ละ record เข้า array
        renderHistory();                                                        // เรียกฟังก์ชันแสดงผลข้อมูล
    });
}

function renderHistory() {                                                      // ฟังก์ชันแสดงผลข้อมูลประวัติบนกราฟและตาราง
    const now = Date.now();                                                     // เวลาปัจจุบันเป็น milliseconds
    const ranges = { '5m': 5*60*1000, '15m': 15*60*1000, '1h': 60*60*1000, '24h': 24*60*60*1000 };  // ค่าช่วงเวลาเป็น ms
    
    // กรองข้อมูลตามช่วงเวลา
    const filtered = historyData.filter(d => {                                  // กรองข้อมูลตาม timeRange ที่เลือก
        if (timeRange === 'all') return true;                                   // ถ้าเลือก 'all' ให้แสดงทั้งหมด
        return (now - getTimestamp(d.id)) <= ranges[timeRange];                 // เก็บเฉพาะข้อมูลในช่วงเวลาที่กำหนด
    });

    // อัปเดตกราฟ
    const labels = [], temps = [], humis = [];                                  // สร้าง arrays สำหรับเก็บข้อมูลกราฟ
    filtered.forEach(d => {                                                     // วนลูปข้อมูลที่กรองแล้ว
        labels.push(new Date(getTimestamp(d.id)).toLocaleTimeString('th-TH', { hour: '2-digit', minute: '2-digit' }));  // เพิ่มเวลาเป็น label
        temps.push(d.temp);                                                     // เพิ่มค่าอุณหภูมิ
        humis.push(d.humi);                                                     // เพิ่มค่าความชื้น
    });
    chart.data.labels = labels;                                                 // ใส่ labels ลง chart
    chart.data.datasets[0].data = temps;                                        // ใส่ข้อมูล temperature ลง dataset แรก
    chart.data.datasets[1].data = humis;                                        // ใส่ข้อมูล humidity ลง dataset ที่สอง
    chart.update();                                                             // อัปเดต chart ให้แสดงผลใหม่

    // อัปเดตตาราง
    const tbody = document.getElementById('history-table');                     // ดึง element ตารางประวัติ
    tbody.innerHTML = '';                                                       // ล้างข้อมูลเดิมในตาราง
    
    const tableData = [...filtered].reverse().slice(0, 15);                    // สร้าง array ใหม่, reverse, และเอาแค่ 15 รายการล่าสุด
    if (tableData.length === 0) {                                               // ถ้าไม่มีข้อมูล
        tbody.innerHTML = '<tr><td colspan="6" class="p-6 text-center text-slate-500">-- ไม่พบข้อมูล --</td></tr>';  // แสดงข้อความว่าไม่พบข้อมูล
        return;                                                                 // หยุดทำงาน
    }

    tableData.forEach(d => {                                                    // วนลูปข้อมูลแต่ละแถว
        const time = new Date(getTimestamp(d.id)).toLocaleTimeString('th-TH', { hour: '2-digit', minute: '2-digit', second: '2-digit' });  // แปลงเวลาเป็นรูปแบบไทย
        const badge = d.mode === "Auto"                                         // สร้าง badge แสดงโหมด AUTO หรือ MANUAL
            ? '<span class="bg-emerald-500/20 text-emerald-400 border border-emerald-500/20 px-2 py-1 rounded-md">AUTO</span>'  // badge สีเขียวสำหรับ AUTO
            : '<span class="bg-rose-500/20 text-rose-400 border border-rose-500/20 px-2 py-1 rounded-md">MANUAL</span>';  // badge สีแดงสำหรับ MANUAL
        
        tbody.innerHTML += `
            <tr class="hover:bg-slate-800/30">
                <td class="p-4 text-slate-400">${time}</td>
                <td class="p-4 ${d.temp > 28 ? 'text-rose-400 font-bold' : 'text-slate-300'}">${parseFloat(d.temp).toFixed(1)}</td>
                <td class="p-4 text-cyan-400">${parseFloat(d.humi).toFixed(1)}</td>
                <td class="p-4 text-amber-300">${d.light}</td>
                <td class="p-4 text-blue-300">${d.soil}</td>
                <td class="p-4">${badge}</td>
            </tr>`;                                                             // สร้าง HTML แถวตารางแสดงข้อมูลเซนเซอร์
    });
}

// ==========================================
// ส่วนที่ 6: ควบคุมอุปกรณ์
// ==========================================

function cmd(device, value) {                                                   // ฟังก์ชันส่งคำสั่งควบคุมอุปกรณ์ (pump, light, fan)
    db.ref().update({                                                           // อัปเดตหลายค่าพร้อมกันใน Firebase
        ['greenhouse/control/' + device]: String(value),                        // ตั้งค่าอุปกรณ์ที่ระบุ (1=เปิด, 0=ปิด)
        'greenhouse/control/mode': "0",                                         // เปลี่ยนเป็น Manual mode
        'greenhouse/realtime/mode': "Override"                                  // อัปเดตสถานะเป็น Override
    });
}

function resume() {                                                             // ฟังก์ชันกลับไปโหมด Auto
    db.ref().update({                                                           // อัปเดตหลายค่าพร้อมกันใน Firebase
        'greenhouse/control/mode': "1",                                         // เปลี่ยนเป็น Auto mode
        'greenhouse/realtime/mode': "Auto"                                      // อัปเดตสถานะเป็น Auto
    });
}

function resetWifi() {                                                          // ฟังก์ชันรีเซ็ต WiFi ของบอร์ด ESP32
    if (confirm("⚠️ รีเซ็ต WiFi? บอร์ดจะรีสตาร์ทและต้องตั้งค่าใหม่")) {         // แสดง confirm dialog
        db.ref('greenhouse/control/reset_wifi').set("1");                       // ส่งคำสั่ง reset_wifi = 1 ไปยัง Firebase
        setTimeout(() => db.ref('greenhouse/control/reset_wifi').set("0"), 3000);  // หลังจาก 3 วินาทีให้เปลี่ยนกลับเป็น 0
    }
}

// ==========================================
// ส่วนที่ 7: ฟังก์ชันช่วย
// ==========================================

// แปลง Firebase Push ID เป็น timestamp
function getTimestamp(id) {                                                     // ฟังก์ชันแปลง Firebase Push ID เป็น timestamp (milliseconds)
    const chars = '-0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ_abcdefghijklmnopqrstuvwxyz';  // ตัวอักษรที่ใช้ใน Push ID (64 ตัว)
    let time = 0;                                                               // ตัวแปรเก็บค่าเวลา
    for (let i = 0; i < 8; i++) time = time * 64 + chars.indexOf(id.charAt(i));  // แปลง 8 ตัวแรกของ ID เป็น timestamp
    return time;                                                                // คืนค่า timestamp
}

// จำกัดค่า 0-100
function clamp(val) {                                                           // ฟังก์ชันจำกัดค่าให้อยู่ในช่วง 0-100
    return Math.min(100, Math.max(0, val));                                     // ค่าต่ำสุด 0, ค่าสูงสุด 100
}

// อัปเดตค่าแสดงผล
function setDisplay(type, val, pct, alert, isWarning) {                         // ฟังก์ชันอัปเดตค่าแสดงผลของเซนเซอร์
    document.getElementById('val-' + type).innerText = val;                     // แสดงค่าดิบของเซนเซอร์
    document.getElementById('pct-' + type).innerText = pct;                     // แสดงค่าเปอร์เซ็นต์
    const el = document.getElementById('alert-' + type);                        // ดึง element แจ้งเตือน
    el.innerText = alert;                                                       // ใส่ข้อความแจ้งเตือน
    el.className = isWarning                                                    // เปลี่ยน class ตามสถานะ
        ? "text-[9px] font-bold py-1 px-3 rounded-lg bg-rose-500/10 text-rose-500 border border-rose-500/10 animate-pulse tracking-wide w-full"  // style แจ้งเตือน (สีแดง + กระพริบ)
        : "text-[9px] font-bold py-1 px-3 rounded-lg bg-emerald-500/10 text-emerald-500 border border-emerald-500/10 tracking-wide w-full";  // style ปกติ (สีเขียว)
}

// อัปเดตวงกลมเซนเซอร์
function setCircle(type, pct, color) {                                          // ฟังก์ชันอัปเดตวงกลมแสดงเปอร์เซ็นต์
    document.getElementById('circle-' + type).style.background = `conic-gradient(${color} ${pct}%, rgba(255,255,255,0.05) 0)`;  // ใช้ conic-gradient วาดวงกลมตามเปอร์เซ็นต์
}

// ==========================================
// ส่วนที่ 8: เริ่มต้นระบบ
// ==========================================

document.addEventListener('DOMContentLoaded', () => {                           // เมื่อ DOM โหลดเสร็จ
    // Enter key สำหรับ login
    document.getElementById('in-user').addEventListener('keypress', e => { if (e.key === 'Enter') doLogin(); });  // กด Enter ที่ช่อง username ให้ login
    document.getElementById('in-pass').addEventListener('keypress', e => { if (e.key === 'Enter') doLogin(); });  // กด Enter ที่ช่อง password ให้ login
    
    // สร้างกราฟและเริ่ม listeners
    initChart();                                                                // เรียกฟังก์ชันสร้างกราฟ
    startRealtimeListener();                                                    // เริ่มฟังข้อมูล realtime
    startHistoryListener();                                                     // เริ่มฟังข้อมูลประวัติ
});
