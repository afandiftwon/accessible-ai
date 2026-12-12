# AccessAble AI — Backend & Dashboard MVP

Implementasi baseline backend/dashboard berdasarkan TDS v1.4. Proyek ini sengaja tidak mengarang pemanggilan CLI atau API `.eim`: mode mock dapat dijalankan dan diuji sekarang, sedangkan adapter runtime Edge Impulse menolak start sampai integrasi runtime Linux yang cocok dengan hasil ekspor model diverifikasi.

## Arsitektur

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
cp .env.example .env
cd backend
python -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
```

Isi `.env` di direktori root repository. Backend membacanya dari lokasi repository, jadi konfigurasi tetap terbaca saat FastAPI dijalankan dari `backend/`:

- `API_TOKEN`: token acak panjang untuk ESP32-CAM dan dashboard.
- `DEVICE_ID`: `accessable-001` sesuai TDS.
- `MQTT_HOST`: `127.0.0.1` untuk backend lokal; gunakan alamat LAN host yang dapat dijangkau ESP32 di firmware.
- `MQTT_PORT`: `1883` untuk Mosquitto lokal tanpa TLS, atau `8883` untuk HiveMQ Cloud.
- `MQTT_TLS`: `false` untuk Mosquitto lokal; `true` untuk HiveMQ Cloud.
- `MQTT_USERNAME` dan `MQTT_PASSWORD`: harus cocok dengan password file Mosquitto atau kredensial HiveMQ; jangan commit `.env`.
- `INFERENCE_MODE=mock` untuk pengembangan/testing.
- `EDGE_IMPULSE_MODEL_PATH` dan `INFERENCE_MODE=edge-impulse` hanya setelah adapter runtime resmi dipasang.
- `CAMERA_STATUS_TIMEOUT_SECONDS` (default `5`): batas umur frame terakhir sebelum status ESP32-CAM menjadi `offline`.
- `TUNNEL_STATUS`: status tunnel manual; gunakan `online` hanya selama tunnel aktif. Nilai ini tidak diperiksa otomatis.

`MQTT` otomatis nonaktif jika host/username/password belum diisi. Backend tetap bisa berjalan tanpa broker.

Firmware ESP32-DevKit menggunakan Mosquitto lokal lewat port `1883` tanpa TLS secara default. Broker harus mengizinkan koneksi dari LAN dan port tersebut jangan diekspos ke internet. Backend lokal memakai `127.0.0.1`; firmware harus memakai alamat LAN komputer yang menjalankan broker, bukan `127.0.0.1` atau nama container Docker.

## Firmware ESP32-CAM

Set `API_TOKEN` in the root `.env`, then copy `firmware/esp32-cam/include/secrets.h.example` to `firmware/esp32-cam/include/secrets.h` and put the same token there. The local `secrets.h` is git-ignored. Build with `pio run -d firmware/esp32-cam`; upload only after confirming the selected serial port belongs to the ESP32-CAM.

## Menjalankan FastAPI

Dari direktori `backend/`:

```bash
uvicorn app.main:app --host 127.0.0.1 --port 8000
```

Pengecekan:

```bash
curl http://127.0.0.1:8000/health
```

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

Jalankan FastAPI pada `127.0.0.1:8000`, lalu konfigurasi tunnel Cloudflare dengan origin service `http://127.0.0.1:8000`. Saat backend dijalankan melalui Docker Compose, `127.0.0.1:8002` juga tersedia sebagai alias loopback ke port container `8000` untuk tunnel yang sudah memakai port tersebut. Untuk named tunnel, buat hostname publik pada dashboard Cloudflare Zero Trust dan arahkan ke origin tersebut. Pastikan hostname HTTPS yang dipakai firmware mengarah ke route FastAPI. Jangan membuka port router inbound. Tunnel status belum dideteksi otomatis; `TUNNEL_STATUS` hanya nilai konfigurasi manual (`unknown` secara default).

Status `unknown` untuk kamera berarti belum ada frame yang berhasil diterima. Setelah frame masuk, kamera dianggap `online` selama frame terakhir lebih baru dari `CAMERA_STATUS_TIMEOUT_SECONDS`; sesudahnya menjadi `offline`. Status ESP32-DevKit baru muncul setelah koneksi MQTT berhasil, sehingga broker/kredensial harus dikonfigurasi dan firmware DevKit harus dibuild serta di-upload ulang. Untuk mengubah status tunnel, set `TUNNEL_STATUS=online` di environment backend hanya ketika tunnel aktif, lalu restart backend.

## Edge Impulse Linux `.eim`

Backend menjalankan model `.eim` di Linux menggunakan Edge Impulse Linux Python SDK
(`ImageImpulseRunner`) dan OpenCV headless. ESP32-CAM hanya mengirim JPEG; inference
tidak berjalan di ESP32-CAM. Adapter memakai preprocessing image yang disediakan SDK
agar resize mengikuti pengaturan model Edge Impulse, lalu mengubah bounding boxes
menjadi koordinat ternormalisasi untuk detection service.

Untuk menjalankan secara lokal, install ulang `backend/requirements.txt`, lalu set:

```bash
export INFERENCE_MODE=edge-impulse
export EDGE_IMPULSE_MODEL_PATH=/absolute/path/to/backend/machine-learning/model/model.eim
```

Model harus merupakan EIM Linux yang mendukung object detection dan arsitektur host
Linux tempat backend berjalan. Adapter menyalin model ke direktori sementara dan
memberi executable permission pada salinan itu; file sumber tidak diubah. Dengan
Docker Compose, model di-mount dari `backend/machine-learning/model` ke `/app/model`,
dan path default container adalah `/app/model/model.eim`. Pastikan model ada sebelum
menjalankan container. Runtime EIM dipakai melalui SDK resmi; jika model tidak dapat
dimulai atau outputnya bukan `bounding_boxes`, backend melaporkan error saat start
atau pemrosesan, bukan membuat hasil deteksi tiruan.

Detection service hanya menampilkan label `Mobil`, `Motor`, dan `Orang`. Model
yang tersedia saat implementasi ini (`backend/machine-learning/model/model.eim`)
melaporkan label `Mobil`, `Orang`, dan `cone`; karena itu `cone` difilter dan model
ini tidak dapat mendeteksi `Motor` sampai model dilatih/ekspor dengan kelas tersebut.

Referensi SDK: <https://github.com/edgeimpulse/linux-sdk-python>.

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
