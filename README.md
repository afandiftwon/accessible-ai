# AccessAble AI — Backend & Dashboard MVP

Implementasi baseline backend/dashboard berdasarkan TDS v1.4. Proyek ini sengaja tidak mengarang pemanggilan CLI atau API `.eim`: mode mock dapat dijalankan dan diuji sekarang, sedangkan adapter runtime Edge Impulse menolak start sampai integrasi runtime Linux yang cocok dengan hasil ekspor model diverifikasi.

<<<<<<< HEAD
## Arsitektur
=======
- ESP32 DevKit reads HC-SR04, receives server-side camera detections over MQTT, runs distance
  status fusion, displays it on an SSD1306 OLED, and publishes MQTT telemetry.
- ESP32-CAM captures VGA JPEG frames and uploads them to the server-side inference endpoint.
- Python backend validates MQTT payloads with Pydantic and stores telemetry and
  device events in SQLite.
- Streamlit dashboard reads the backend state, shows status/history, and optionally
  fetches the camera snapshot.
>>>>>>> b0185e8 (ini firmware esp32-main)

- ESP32-CAM mengirim satu JPEG VGA melalui `POST /api/v1/frame`.
- FastAPI memvalidasi Bearer Token, `X-Device-Id`, `X-Sequence-Id`, MIME, ukuran, dan dekode JPEG.
- Pillow mengubah JPEG menjadi RGB lalu stretch resize ke 320×320. Ini mengubah rasio 4:3 menjadi 1:1 secara eksplisit; belum menggunakan crop atau letterbox.
- Detection service memfilter kelas Mobil, Motor, Orang dengan threshold 0.5 dan membentuk payload sesuai TDS.
- Paho MQTT memakai TLS ke HiveMQ Cloud, publish detection dan subscribe telemetry/status/events.
- RAM cache menyimpan state terbaru, satu JPEG terakhir, dan bounded error history.
- Streamlit mengambil state lewat HTTP internal; dashboard tidak membuat koneksi MQTT.

## Struktur

```text
backend/
  app/{api,config,inference,mqtt,schemas,services,state}/
  tests/
  .env.example
  requirements.txt
 dashboard/
  app.py
  components/
```

## Persiapan

Disarankan Python 3.11 atau lebih baru.

```bash
cd backend
python -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
cp .env.example .env
```

<<<<<<< HEAD
Isi `.env`:

- `API_TOKEN`: token acak panjang untuk ESP32-CAM dan dashboard.
- `DEVICE_ID`: `accessable-001` sesuai TDS.
- `MQTT_HOST`: hostname cluster HiveMQ Cloud tanpa skema.
- `MQTT_PORT`: 8883.
- `MQTT_USERNAME` dan `MQTT_PASSWORD`: kredensial HiveMQ, jangan commit `.env`.
- `INFERENCE_MODE=mock` untuk pengembangan/testing.
- `EDGE_IMPULSE_MODEL_PATH` dan `INFERENCE_MODE=edge-impulse` hanya setelah adapter runtime resmi dipasang.
=======
Edit Wi-Fi and HiveMQ Cloud settings in
`firmware/esp32-main/src/main.cpp`: Wi-Fi SSID/password, broker hostname,
port `8883`, and MQTT username/password. Do not commit real credentials.

Wire HC-SR04 TRIG/ECHO to GPIO25/GPIO26; use the documented 1 kΩ / 1.8 kΩ
voltage divider on ECHO. Connect the passive buzzer to GPIO27 and the OLED
SDA/SCL to GPIO21/GPIO22. Share ground between all connected modules. Build
and upload `firmware/esp32-main` using PlatformIO.
>>>>>>> b0185e8 (ini firmware esp32-main)

`MQTT` otomatis nonaktif jika host/username/password belum diisi. Backend tetap bisa berjalan tanpa broker.

## Menjalankan FastAPI

Dari direktori `backend/`:

<<<<<<< HEAD
```bash
uvicorn app.main:app --host 127.0.0.1 --port 8000
```
=======
The camera firmware uploads JPEG frames for server-side inference. ESP32-CAM
does not perform FOMO inference on-device in the revised MVP.
>>>>>>> b0185e8 (ini firmware esp32-main)

Pengecekan:

<<<<<<< HEAD
```bash
curl http://127.0.0.1:8000/health
```
=======
- `accessable-001/detection`: QoS 1; ESP32 DevKit subscribes for server-side inference results.
- `accessable-001/telemetry`: QoS 0, not retained.
- `accessable-001/status`: QoS 1, retained; Last Will reports offline.
- `accessable-001/events`: QoS 1, event history.
>>>>>>> b0185e8 (ini firmware esp32-main)

Upload JPEG mentah (bukan multipart):

```bash
curl -X POST http://127.0.0.1:8000/api/v1/frame \
  -H 'Authorization: Bearer YOUR_API_TOKEN' \
  -H 'Content-Type: image/jpeg' \
  -H 'X-Device-Id: accessable-001' \
  -H 'X-Sequence-Id: 1' \
  --data-binary @frame.jpg
```

Endpoint tambahan untuk dashboard, keduanya memakai Bearer Token:

- `GET /api/v1/state`: state JSON tanpa bytes frame.
- `GET /api/v1/frame/latest`: JPEG terbaru.

`GET /health` sengaja publik agar health probe sederhana dapat dipakai.

## Menjalankan Streamlit

Di terminal lain:

```bash
cd dashboard
python -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
export DASHBOARD_API_URL=http://127.0.0.1:8000
export DASHBOARD_API_TOKEN='YOUR_API_TOKEN'
streamlit run app.py
```

Dashboard refresh berkala menggunakan Streamlit fragment dan hanya melakukan HTTP polling. Ia tidak membuat MQTT client.

## Cloudflare Tunnel

Jalankan FastAPI pada `127.0.0.1:8000`, lalu konfigurasi tunnel Cloudflare dengan origin service `http://127.0.0.1:8000`. Untuk named tunnel, buat hostname publik pada dashboard Cloudflare Zero Trust dan arahkan ke origin tersebut. Pastikan hostname HTTPS yang dipakai firmware mengarah ke route FastAPI. Jangan membuka port router inbound. Tunnel status belum dideteksi otomatis; `TUNNEL_STATUS` hanya nilai konfigurasi manual (`unknown` secara default).

## Edge Impulse Linux `.eim`

Model path dibaca dari `EDGE_IMPULSE_MODEL_PATH`. Namun file `.eim` bukan bukti bahwa executable/runtime tertentu tersedia. Dokumentasi resmi Edge Impulse untuk Linux: <https://docs.edgeimpulse.com/docs/edge-impulse-for-linux>.

Implementasi ini tidak menebak nama binary, flag, stdin/stdout protocol, ataupun API Python. `EdgeImpulseEimEngine` melakukan pemeriksaan path lalu fail-closed dengan pesan konfigurasi runtime belum tersedia. Agar inference riil aktif, verifikasi dokumentasi dan runtime yang benar-benar disediakan untuk model hasil ekspor, lalu implementasikan adapter `InferenceEngine.predict()` dengan output `RawDetection` (`label`, `confidence`, `x`, `y`, `width`, `height`). Setelah itu tambahkan integration test dengan model/runtime tersebut. Jangan set mode `edge-impulse` sebelum adapter selesai.

## HiveMQ Cloud

Buat cluster dan kredensial pada HiveMQ Cloud, lalu isi environment variables. Backend memakai TLS certificate verification, username/password, keepalive 45 detik, exponential backoff untuk koneksi ulang, dan LWT retained di `accessable-001/status`. Subscription: telemetry QoS 0, status QoS 1, events QoS 1. Detection publish QoS 1 non-retained.

Payload telemetry divalidasi ketat sesuai contoh TDS. Untuk status/events, karena TDS belum menetapkan schema JSON lengkap, implementasi hanya memvalidasi JSON object dan `device_id`; status membedakan `device: "esp32-cam"` dari perangkat lain. Samakan field status dari firmware sebelum integrasi lapangan.

## Testing

Dari `backend/`:

```bash
pytest -q
```

Unit test tidak membutuhkan broker atau model Edge Impulse. Untuk menjalankan linting opsional, install `ruff` lalu:

```bash
ruff check app tests
```

## Batasan dan keputusan implementasi

- Model `.eim` nyata belum diintegrasikan; mode mock mengembalikan array detections kosong.
- Tidak ada SQL database.
- Hanya satu JPEG terakhir disimpan di RAM; tidak ada antrean frame.
- Rate limit baseline 250 ms per proses; sesuaikan dengan interval kamera 500 ms.
- Sequence frame disimpan dalam RAM dan hilang saat restart.
- `POST /api/v1/frame` menerima body JPEG raw, bukan multipart.
- `GET /health` memeriksa proses API, bukan keseluruhan dependensi.
- `INFERENCE_TIMEOUT_SECONDS` disediakan sebagai konfigurasi awal, tetapi hard timeout yang dapat menghentikan proses inference native belum diterapkan karena runtime `.eim` belum dipastikan.
- Batasan keselamatan TDS tetap berlaku: prototype ini bukan alat navigasi keselamatan tervalidasi.

## Troubleshooting

- `503 API_TOKEN is not configured`: isi `API_TOKEN` pada environment backend.
- `401`: cek header `Authorization: Bearer ...`.
- `409`: sequence harus selalu meningkat; jangan mengirim ulang sequence lama.
- `429`: kurangi frekuensi upload atau sesuaikan `FRAME_MIN_INTERVAL_MS`.
- `415`: kirim `Content-Type: image/jpeg`.
- MQTT `disabled`: isi `MQTT_HOST`, `MQTT_USERNAME`, `MQTT_PASSWORD`.
- MQTT `disconnected`: cek hostname/port 8883, kredensial, akses internet, dan waktu sistem/TLS.
- Edge Impulse adapter error: runtime `.eim` belum dipasang/diintegrasikan; gunakan mock sampai adapter diverifikasi.
- Dashboard unauthorized: samakan `DASHBOARD_API_TOKEN` dengan `API_TOKEN`.
