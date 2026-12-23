# Hướng dẫn Setup trên PC (Phase 2): Kết nối ESP32-S3 với Hermes Agent điều khiển PC

Tài liệu này hướng dẫn từng bước thiết lập phần **PC Local** để kết nối với bo mạch **Freenove ESP32-S3 (`FNK0104B` / `ES3C28P`)** đã nạp sẵn firmware `xiaozhi-hermes-pc/firmware/es3c28p-xiaozhi-client`.

---

## 1. Tổng quan kiến trúc & Giao thức hiện có trên Board

Firmware hiện chạy trên ESP32-S3 hỗ trợ giao thức WebSocket tương thích XiaoZhi (dùng **PCM 16 kHz 16-bit mono** để nhẹ RAM/CPU):

1. **Khi board kết nối WebSocket (`WS URL`):**
   - Gửi JSON bắt tay:
     ```json
     {"type":"hello","version":1,"transport":"websocket","audio_params":{"format":"pcm","sample_rate":16000,"channels":1,"frame_duration":20}}
     ```
2. **Khi nhấn `Tap to Talk` (hoặc giữ nút `BOOT` `GPIO 0`):**
   - Gửi `{"type":"listen","state":"start","mode":"manual"}`
   - Stream liên tục frame nhị phân **PCM 16-bit signed mono 16 kHz** (mỗi frame `320` samples = `640` bytes / `20ms`)
   - Gửi `{"type":"listen","state":"stop"}` khi dừng.
3. **Khi bấm 4 nút lệnh nhanh trên màn hình (`Browser`, `Vol -`, `Vol +`, `Lock PC`):**
   - Gửi `{"type":"listen","state":"detect","text":"open browser"}` (hoặc `"volume down"`, `"volume up"`, `"lock pc"`).
4. **Dữ liệu PC gửi về Board:**
   - **Text (`TEXT` frame):** JSON có trường `"text"` (ví dụ `{"type":"tts","state":"sentence_start","text":"Đã mở trình duyệt."}`) → tự hiển thị lên màn hình `XiaoZhi`.
   - **Âm thanh (`BINARY` frame):** PCM 16-bit signed mono `16000 Hz` → tự mở loa `ES8311` phát trực tiếp và tự mute sau `350ms` khi phát xong.

---

## 2. Kiểm tra môi trường PC hiện tại

Theo kiểm tra trên máy của bạn:
- **Đã có sẵn:** `Python 3.13` (đã cài sẵn `fastapi`, `uvicorn`, `websockets`, `openai`, `pyserial`, `esptool`), `Node.js`, `Git`, `uv`.
- **Chưa cài:** `WSL2 distro (Ubuntu)`, `Hermes Agent`, `Docker`, `ESP-IDF`.
- **Lưu ý tài nguyên máy:** RAM vật lý hiện tại là **4 GB** → nên tránh chạy Docker nặng hoặc model LLM local lớn trên máy này; ưu tiên **Hermes dùng API LLM cloud** (Gemini / OpenRouter / OpenAI) hoặc **Python bridge nhẹ**.

---

## 3. Bước 1: Cài đặt & Cấu hình Hermes Agent

> [!NOTE]
> Hermes Agent hỗ trợ tốt nhất trên **WSL2 (Ubuntu)** trên Windows. Nếu bạn cài Hermes trong WSL2, hãy làm thêm Bước 3 để WSL2 gọi được các thao tác GUI/âm lượng trên Windows thật.

### 3.1. Cài WSL2 Ubuntu (chạy PowerShell quyền Administrator)
```powershell
wsl --install -d Ubuntu-22.04
```
Sau khi khởi động lại máy và tạo user/password Ubuntu, mở terminal **Ubuntu (WSL2)** và cài Hermes Agent theo tài liệu chính thức của Nous Research (`hermes-agent`).

### 3.2. Bật `api_server` của Hermes (`:8642/v1`)
Tham khảo 2 file mẫu đã chuẩn bị sẵn trong dự án:
- [templates/hermes/.env.example](file:///c:/Users/longnh40/Desktop/Code/ESP32/xiaozhi-hermes-pc/templates/hermes/.env.example)
- [templates/hermes/config.yaml.example](file:///c:/Users/longnh40/Desktop/Code/ESP32/xiaozhi-hermes-pc/templates/hermes/config.yaml.example)

1. Tạo/cập nhật `~/.hermes/.env` (trong Ubuntu WSL2):
   ```env
   API_SERVER_ENABLED=true
   API_SERVER_KEY=dat-mot-chuoi-bi-mat-manh-o-day
   API_SERVER_CORS_ORIGINS=http://127.0.0.1:8000,http://localhost:8000

   # Điền API key của provider bạn dùng (OpenRouter / OpenAI / Gemini...)
   OPENROUTER_API_KEY=...
   ```
2. Cập nhật `~/.hermes/config.yaml`:
   ```yaml
   platforms:
     api_server:
       enabled: true
       host: 127.0.0.1
       port: 8642
     webhook:
       enabled: true
       extra:
         host: 127.0.0.1
         port: 8644
   ```
3. Khởi động Hermes Gateway:
   ```bash
   hermes gateway run --replace
   ```
4. Kiểm tra API Server hoạt động:
   ```bash
   curl -s http://127.0.0.1:8642/v1/models -H "Authorization: Bearer dat-mot-chuoi-bi-mat-manh-o-day"
   ```

---

## 4. Bước 2: Cài Skill `windows-pc-control` cho Hermes

Bộ skill điều khiển Windows an toàn (có `allowlist.json` và bảo vệ xác nhận khi tắt/khởi động lại máy) đã được chuẩn bị sẵn trong workspace:
- Skill chính: [hermes-skills/windows-pc-control/SKILL.md](file:///c:/Users/longnh40/Desktop/Code/ESP32/xiaozhi-hermes-pc/hermes-skills/windows-pc-control/SKILL.md)
- Script thực thi: [hermes-skills/windows-pc-control/scripts/pc_actions.py](file:///c:/Users/longnh40/Desktop/Code/ESP32/xiaozhi-hermes-pc/hermes-skills/windows-pc-control/scripts/pc_actions.py)
- Danh sách cho phép: [hermes-skills/windows-pc-control/references/allowlist.json](file:///c:/Users/longnh40/Desktop/Code/ESP32/xiaozhi-hermes-pc/hermes-skills/windows-pc-control/references/allowlist.json)

### 4.1. Các lệnh `pc_actions.py` hỗ trợ sẵn
- **Thông tin PC:** `python pc_actions.py status --json`
- **Mở trình duyệt / tìm kiếm:**
  - `python pc_actions.py browser --url "https://google.com" --json`
  - `python pc_actions.py browser --search "thời tiết hôm nay" --json`
- **Âm lượng & Media:** `python pc_actions.py media --action volume_down --steps 3 --json` (`volume_up`, `volume_down`, `volume_mute`, `play_pause`, `next_track`, `prev_track`)
- **Mở app trong allowlist:** `python pc_actions.py app --name notepad --json` (`notepad`, `calc`, `explorer`, `terminal`, `edge`, `chrome`)
- **Nguồn / Màn hình:** `python pc_actions.py power --action lock --json` (`lock`, `sleep`, `display_off`, `shutdown --confirm`, `restart --confirm`, `cancel_shutdown`)

### 4.2. Chép skill vào Hermes (trong WSL2)
```bash
mkdir -p ~/.hermes/skills
cp -r /mnt/c/Users/longnh40/Desktop/Code/ESP32/xiaozhi-hermes-pc/hermes-skills/windows-pc-control ~/.hermes/skills/
```

---

## 5. Bước 3: Cho phép WSL2 điều khiển Windows thật

Vì `pc_actions.py` dùng Windows API (`user32.dll`, `webbrowser`, `shutdown.exe`), nếu **Hermes chạy trong WSL2**, bạn có 2 cách để gọi sang Windows:

### Cách A (Đơn giản nhất — dùng WSL Interop)
WSL2 mặc định gọi được `python.exe` của Windows trực tiếp bằng đường dẫn `/mnt/c/...`:
```bash
/mnt/c/Users/longnh40/AppData/Local/Microsoft/WindowsApps/python.exe \
  C:\\Users\\longnh40\\Desktop\\Code\\ESP32\\xiaozhi-hermes-pc\\hermes-skills\\windows-pc-control\\scripts\\pc_actions.py status --json
```
*(Nếu dùng cách này, chỉnh đường dẫn gọi script trong `~/.hermes/skills/windows-pc-control/SKILL.md` thành lệnh trên.)*

### Cách B (Tách service — sạch và nhanh hơn)
Chạy một HTTP server Python nhỏ trên Windows (`127.0.0.1:8765`, có Bearer token) nhận lệnh JSON và gọi hàm trong `pc_actions.py`, để Hermes trong WSL2 chỉ cần gọi HTTP `POST http://127.0.0.1:8765/run`.

---

## 6. Bước 4: Tầng WebSocket Bridge / `xiaozhi-esp32-server`

Bạn có 2 lựa chọn để nối **ESP32-S3 (`PCM 16kHz`)** với **Hermes (`:8642/v1`)**:

### Lựa chọn 1: Python Bridge nhẹ trên Windows (Khuyên dùng cho máy 4 GB RAM & firmware hiện tại)
Vì firmware `xiaozhi-hermes-pc/firmware/es3c28p-xiaozhi-client` đang stream **PCM 16 kHz thô** (chưa nén Opus) và PC bạn đã cài sẵn `fastapi`, `uvicorn`, `websockets`, `openai`:
1. Chạy một bridge Python lắng nghe WebSocket ở cổng `8000` (bind `0.0.0.0:8000`, path `/xiaozhi/v1/`):
   - Khi nhận `{"type":"listen","state":"detect","text":"..."}` (từ 4 nút bấm nhanh): gửi thẳng `text` đó tới `http://127.0.0.1:8642/v1/chat/completions` (`model="hermes-agent"`, header `Authorization: Bearer <API_SERVER_KEY>`).
   - Khi nhận audio PCM (`listen start` → binary frames → `listen stop`): lưu tạm buffer WAV 16 kHz → chạy STT (ví dụ `faster-whisper` bản `tiny`/`base` trên CPU hoặc Speech-to-Text API) thành văn bản → gửi sang Hermes `:8642/v1`.
   - Nhận câu trả lời text từ Hermes:
     1. Gửi JSON `{"type":"tts","state":"sentence_start","text":"<câu trả lời>"}` qua WebSocket để hiện lên màn hình ESP32.
     2. Chuyển text thành audio **PCM 16 kHz 16-bit mono** (ví dụ bằng `edge-tts` + `pydub`/`ffmpeg`, hoặc `piper-tts`) và gửi thành từng chunk nhị phân `640` bytes (`20ms`) về ESP32 để phát loa.

### Lựa chọn 2: Dùng `xiaozhi-esp32-server` đầy đủ
Nếu bạn muốn dùng trọn bộ `xinnan-tech/xiaozhi-esp32-server`:
1. Cấu hình `LLM` trong `config.yaml` của `xiaozhi-esp32-server` theo file mẫu [templates/xiaozhi-server/config.yaml.example](file:///c:/Users/longnh40/Desktop/Code/ESP32/xiaozhi-hermes-pc/templates/xiaozhi-server/config.yaml.example):
   ```yaml
   selected_module:
     LLM: OpenAILLM

   LLM:
     OpenAILLM:
       type: openai
       model_name: hermes-agent
       api_key: "dat-mot-chuoi-bi-mat-manh-o-day"
       url: "http://127.0.0.1:8642/v1"   # hoặc http://host.docker.internal:8642/v1 nếu dùng Docker
   ```
2. **Lưu ý tương thích codec âm thanh:** `xiaozhi-esp32-server` chuẩn mặc định giao tiếp bằng **Opus**. Để dùng với `xiaozhi-esp32-server` chuẩn, bạn cần:
   - Hoặc cài `ESP-IDF >= v6.0.1` và nạp firmware gốc `78/xiaozhi-esp32` (đã có Opus + wake-word `ESP-SR`) với bảng chân `FNK0104B`/`ES3C28P` trong [BOARD_INFO.md](file:///c:/Users/longnh40/Desktop/Code/ESP32/BOARD_INFO.md),
   - Hoặc thêm bộ mã hóa/giải mã `libopus` vào firmware `es3c28p-xiaozhi-client`.

---

## 7. Bước 5: Mở Firewall Windows & Kết nối từ ESP32-S3

1. **Lấy địa chỉ IP LAN của PC:**
   ```powershell
   python xiaozhi-hermes-pc\hermes-skills\windows-pc-control\scripts\pc_actions.py status --json
   ```
   *(Lần kiểm tra gần nhất IP máy bạn là `192.168.218.90` — có thể thay đổi tùy router/Wi-Fi).*
2. **Mở cổng `8000` (WebSocket server) trên Windows Firewall** (chỉ cho mạng Private/LAN):
   ```powershell
   New-NetFirewallRule -DisplayName "XiaoZhi Local WS 8000" -Direction Inbound -Protocol TCP -LocalPort 8000 -Profile Private -Action Allow
   ```
   *(Không cần mở cổng `8642` của Hermes ra LAN nếu bridge WebSocket chạy trên chính máy PC này.)*
3. **Nhập `WS URL` lên ESP32-S3:**
   - Mở tab **`Setup`** trên màn hình cảm ứng ESP32-S3.
   - Chạm vào ô **`ws://...`**, nhập:
     ```text
     ws://<IP_PC_CUA_BAN>:8000/xiaozhi/v1/
     ```
   - Bấm **`Save WS`**.
   - Hoặc cấu hình qua cổng `COM9`:
     ```text
     server ws://<IP_PC_CUA_BAN>:8000/xiaozhi/v1/
     ```

---

## 8. Checklist kiểm thử End-to-End

1. **Test riêng Skill PC Control (Windows):**
   ```powershell
   python -m unittest discover -s "xiaozhi-hermes-pc\hermes-skills\windows-pc-control\tests" -v
   python xiaozhi-hermes-pc\hermes-skills\windows-pc-control\scripts\pc_actions.py browser --url "https://example.com" --dry-run --json
   ```
2. **Test riêng Hermes `api_server`:**
   Gửi thử `POST http://127.0.0.1:8642/v1/chat/completions` yêu cầu `"kiểm tra RAM và IP máy tính"` → xác nhận Hermes gọi `pc_actions.py status --json` và trả kết quả đúng.
3. **Test từ Board ESP32-S3:**
   - Kiểm tra tab **`Setup`** hiển thị `XiaoZhi Connected`.
   - Bấm nút **`Browser`** ở tab **`XiaoZhi`** → trình duyệt trên PC tự mở.
   - Bấm **`Tap to Talk`**, nói *"Giảm âm lượng"* → màn hình hiện phản hồi và loa trên board phát câu trả lời từ Hermes.
