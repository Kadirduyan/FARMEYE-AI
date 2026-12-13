# 🐄 FARMEYE™ AI — Akıllı Çiftlik Gözetim, İnek Davranış Analizi ve Güvenlik Sistemi

<p align="center">
  <img src="https://img.shields.io/badge/C%2B%2B-17-00599C?style=for-the-badge&logo=c%2B%2B" alt="C++17" />
  <img src="https://img.shields.io/badge/Qt-6.x%20(OpenGL)-41CD52?style=for-the-badge&logo=qt" alt="Qt6" />
  <img src="https://img.shields.io/badge/YOLOv8-ONNX%20%2F%20OpenCV%20DNN-5C3EE8?style=for-the-badge&logo=opencv" alt="YOLOv8 ONNX" />
  <img src="https://img.shields.io/badge/GStreamer-1.0-E53935?style=for-the-badge" alt="GStreamer" />
  <img src="https://img.shields.io/badge/SQLite-3-003B57?style=for-the-badge&logo=sqlite" alt="SQLite" />
  <img src="https://img.shields.io/badge/Docker-Ready-2496ED?style=for-the-badge&logo=docker" alt="Docker" />
</p>

**FARMEYE™ AI**, büyükbaş hayvancılık işletmeleri ve modern çiftlikler için geliştirilmiş, **C++17, Qt6 (OpenGL), GStreamer, OpenCV DNN ve özel eğitilmiş YOLOv8 (`yolov8n_cow.onnx`)** tabanlı gerçek zamanlı bir **akıllı sürü takip, davranış analizi ve çevre güvenlik sistemidir**.

---

## 🌟 Temel Özellikler

- **🐄 Özel Eğitilmiş YOLOv8 İnek Modeli (`yolov8n_cow.onnx`):**
  - Arkadan (`72` görüntü), yandan (`71` görüntü) ve önden/ahır içi (`25` görüntü + CBVD-5 video veri seti `3.199` kare etiketi) toplam **168 yüksek çözünürlüklü sahne ve 212 inek örneği** ile ince ayar (fine-tune) yapılmış özel model.
  - Doğrulama setinde **%92.5 Precision (Kesinlik)** ve normalize karmaşıklık matrisinde **%95 Doğru Pozitif (True Positive)** yakalama başarısı (mAP@50: 0.584).
  - Program genel YOLOv8 modeliyle birlikte çalıştırır. Genel model olarak `yolov8m` → `yolov8s` → `yolov8n` sırasıyla bilgisayarın yeterince hızlı çalıştırabildiği (kare başına ≤ 400 ms) ilk model seçilir: özel model genel modelin kaçırdığı inekleri ekler, insan ve diğer canlılarda genel modelin kararı geçerlidir.
- **📊 Gerçek Zamanlı İnek Davranış Analizi (`BehaviorAnalyzer` & `FarmEyeStore`):**
  - **Yemlik & Suluk ROI Takibi:** İneklerin yemlik ve suluk bölgelerinde geçirdiği günlük sürelerin saniye bazında SQLite (`farmeye.db`) veritabanına kaydedilmesi.
  - **Yatma / Dinlenme Tespiti:** Kutu, aynı ineğin ayaktaki ölçüsüne göre belirgin alçalıp yatıklaşır ve inek 3 saniye hareketsiz kalırsa yatma başlangıç/bitiş olayları (`LieStart`, `LieEnd`) kaydedilir.
  - **Topallık Şüphesi (prototip):** Kesintisiz yürüyüşte hız varyasyon katsayısı (`CV > 0.35`) yüksek kalırsa uyarı üretilir. Teşhis değildir; dur-kalk yürüyüş sayılmaz.
  - **4 kamera birden:** Seçili olmayan kameralar da analiz edilir, olaylar uyarı akışında kamera numarasıyla görünür.
- **👤 Kalıcı İnsan Kimliklendirme (`PersonIdentityStore`):**
  - Çiftlik personeli veya yabancı kişileri renk histogramı + uzamsal izleme (Ghost IoU) ile tekil kalıcı ID (`ID 005`, `ID 014`) altında takip etme ve arayüzden kişi isimlendirme (`people.db`).
- **🚨 Gelişmiş Uyarı Akışı & 5 Saniyelik Olay Klip Kaydı (`FrameRingBuffer`):**
  - **Yeşil:** Hedef hayvan (`İNEK ALGILANDI`)
  - **Sarı / Mor:** Tanımsız veya İsimli İnsan (`İNSAN ALGILANDI` / `ALİ ALGILANDI`)
  - **Kırmızı:** Yabancı / Başka Canlı (`BAŞKA CANLI`)
  - Her uyarı kartında tek tıkla son 5 saniyelik anlık video klibini oynatma (`ClipPlayerDialog`).
- **🎥 4 Kameralı Düşük Gecikmeli GStreamer & OpenCV Pipeline:**
  - RTSP IP kameralar, USB/Webcam ve yerel MP4 video akışlarını eşzamanlı yürüten çok iş parçacıklı (`CaptureWorker` + `InferenceWorker`) mimari.

---

## 📸 Uygulama ve Eğitim Ekran Görüntüleri

### 1. Kontrol Merkezi
![Kontrol Merkezi](docs/screenshots/01_ui_control_center.png)

### 2. Canlı İnek Takibi ve Uyarı Akışı
> Kamera görüntüleri, veri setindeki fotoğraflardan hazırlanmış test videolarıdır.

![Canlı inek takibi](docs/screenshots/02_ui_cow_tracking.png)

### 3. Kalabalık Yemlik ve Arkadan Görünen İnek
![Kalabalık yemlik](docs/screenshots/03_ui_crowded_feeder.png)
![Arkadan görünen inek](docs/screenshots/04_ui_rear_cow.png)

### 4. Özel İnek Modelinin Fotoğraflar Üzerindeki Tespitleri (`yolov8n_cow`)
> Bu görsel uygulamanın ekran görüntüsü değildir; [`capture_ui_screenshots.py`](scripts/capture_ui_screenshots.py) ile dört fotoğraftan oluşturulmuştur. Yemlik bölgesi örnek olarak çizilmiştir.

![Özel inek modeli tespit örnekleri](docs/screenshots/06_barn_4cam_cow_behavior_analysis.png)

---

## 📏 Tespit Ölçümleri
Programın kurallarıyla, COCO val2017'den seçilen 337 etiketli fotoğrafta (87'si inekli) ölçüldü. Eşikler de aynı fotoğraflarda seçildi. Gerçek çiftlik ölçümü değildir.

| | Önceki (`yolov8n`) | Şimdiki (`yolov8m`) |
| :--- | :--- | :--- |
| Bulunan inek/koyun | %64,8 | **%79,2** |
| İnek kararlarının doğruluğu | %75,0 | **%86,0** |
| "Başka canlı" sanılan büyük inek | 7 / 128 | **4 / 128** |
| Doğru bulunan köpek/at | %69,9 | **%81,5** |

---

## 🧠 YOLOv8 İnek Modeli Eğitim Sonuçları

Çiftlik veri seti (`arkadan`, `yandan`, `onden` ve `CBVD-5` ahır videoları) kullanılarak eğitilen `yolov8n_cow.onnx` modelinin doğrulama çıktıları:

| Metrik | Değer |
| :--- | :--- |
| **Model Mimarisi** | YOLOv8n (Custom Single-Class `inek` + COCO Multi-Class) |
| **Giriş Çözünürlüğü** | `640 x 640` (Letterbox) |
| **Precision (Kesinlik)** | **0.925 (%92.5)** |
| **True Positive (Karmaşıklık Matrisi)** | **0.95 (%95.0)** |
| **mAP@50** | **0.584** |
| **Çıkarım Formatı** | ONNX (`models/yolov8n_cow.onnx` & `models/yolov8n.onnx`) |

### Doğrulama Seti İnek Tahminleri (`val_batch0_pred.jpg`)
![YOLOv8 Doğrulama Tahminleri](docs/screenshots/07_yolov8_cow_val_predictions.jpg)

### Eğitim Kayıp ve Başarım Grafikleri (`results.png`)
![YOLOv8 Eğitim Grafikleri](docs/screenshots/08_yolov8_training_curves.png)

### Normalize Karmaşıklık Matrisi & Veri Seti Etiket Dağılımı
| Karmaşıklık Matrisi (`confusion_matrix_normalized.png`) | Veri Seti Etiket Dağılımı (`labels.jpg`) |
| :---: | :---: |
| ![Confusion Matrix](docs/screenshots/09_yolov8_confusion_matrix.png) | ![Etiket Dağılımı](docs/screenshots/10_dataset_label_distribution.jpg) |

---

## 🏗️ Proje Mimarisi

```text
FARMEYE-AI/
├── CMakeLists.txt                  # C++17 CMake yapılandırması (farmeye_engine & FarmEyeAI)
├── Dockerfile                      # Multi-stage Debian 13 C++17 / Qt6 / OpenCV / GStreamer imajı
├── docker-compose.yml              # Headless Engine ve Qt6 UI servis tanımları
├── config/
│   └── cameras.json                # 4 kameralı RTSP / Webcam / MP4 kaynak yapılandırması
├── models/
│   ├── yolov8m.onnx                # Genel model (İnek, İnsan, Başka Canlı): en isabetli
│   ├── yolov8s.onnx                # Genel model: orta hızlı bilgisayarlar için
│   ├── yolov8n.onnx                # Genel model: yavaş bilgisayarlar için
│   └── yolov8n_cow.onnx            # Çiftlik veri setiyle eğitilmiş özel inek ONNX modeli
├── docs/                           # Motor ve GStreamer anlatımı, geliştirme günlüğü, ekran görüntüleri
├── build_ui.bat                    # Windows: derleme
├── deploy_and_run.bat              # Windows: gerekli DLL'leri kopyalama ve çalıştırma
├── src/
│   ├── main.cpp                    # Qt6 masaüstü uygulaması giriş noktası
│   ├── app/
│   │   ├── pipeline_controller.*   # Çoklu kamera CaptureWorker & InferenceWorker yönetimi
│   │   ├── behavior_analyzer.*     # Yemlik/Suluk ROI, yatma ve topallık şüphesi analizi
│   │   ├── farmeye_store.*         # SQLite inek davranış ve günlük özet veritabanı (farmeye.db)
│   │   ├── person_identity_store.* # Kalıcı insan ID ve isimlendirme veritabanı (people.db)
│   │   ├── frame_ring_buffer.*     # Sıfır kopya BGR halka tampon ve 5 sn olay klibi
│   │   └── system_monitor.*        # Gerçek zamanlı CPU, GPU ve Ağ bant genişliği izleyici
│   ├── engine/
│   │   ├── engine_main.cpp         # Konsol tabanlı headless AI motoru (farmeye_engine)
│   │   ├── GstCameraCapture.*      # GStreamer + OpenCV VideoCapture hibrit yakalama katmanı
│   │   ├── InferenceEngine.*       # OpenCV DNN YOLOv8 ONNX çıkarım motoru
│   │   ├── class_policy.*          # İnek / İnsan / Başka Canlı sınıflandırma ve iç içe kutu filtreleme
│   │   └── preprocess.*            # 640x640 letterbox ve orijinal koordinat geri eşleme
│   ├── tracking/
│   │   └── tracker.*               # IoU tabanlı çoklu nesne takipçisi (MOT)
│   └── ui/
│       ├── mainwindow.*            # Ana kontrol merkezi ve kamera/uyarı panelleri
│       ├── video_gl_widget.*       # OpenGL hızlandırmalı HUD ve takip kutusu çizimi
│       ├── alert_list_panel.*      # Filtrelenebilir canlı uyarı kartları
│       ├── camera_grid_panel.*     # 4'lü canlı kamera önizleme ızgarası
│       └── clip_player_dialog.*    # 5 saniyelik olay tekrar oynatıcı
├── tests/
│   └── test_behavior.cpp           # Davranış, veritabanı ve model birleştirme testleri
└── scripts/
    ├── auto_label_cows.py          # Fotoğrafları genel modelle otomatik etiketleme
    ├── prepare_and_train_yolo.py   # Eksik etiket tamamlama, CBVD-5 dönüşümü ve veri seti hazırlama
    ├── train_cow_model.py          # YOLOv8 özel inek modeli eğitimi ve ONNX dışa aktarımı
    └── capture_ui_screenshots.py   # Çoklu kamera davranış analizi ve ekran görüntüsü üretici
```

---

## 🐳 Docker ile Çalıştırma

Proje, tüm C++17 bağımlılıklarını (`Qt6`, `OpenCV DNN`, `GStreamer 1.0`, `SQLite3`) içeren çok aşamalı (**multi-stage**) [`Dockerfile`](Dockerfile) ve [`docker-compose.yml`](docker-compose.yml) ile paketlenmiştir.

```bash
# 1. Docker imajını derleyin ve headless AI motorunu başlatın
docker compose up --build

# 2. Tekil video veya RTSP akışı üzerinde konsol motorunu çalıştırın
docker compose run --rm farmeye-engine \
  /data/inekvideolar/videolar/1.mp4
```

---

## 💻 Yerel Kurulum ve Derleme (Windows / Linux)

### Gereksinimler
- **CMake** `>= 3.16` & **C++17** uyumlu derleyici (MSVC 2022 veya GCC 11+)
- **Qt 6** (`Widgets`, `OpenGL`, `OpenGLWidgets`, `Gui`, `Sql`)
- **OpenCV 4.8+** (`core`, `imgproc`, `imgcodecs`, `highgui`, `dnn`, `videoio`)
- **GStreamer 1.0** *(Opsiyonel — bulunmadığında otomatik olarak OpenCV `VideoCapture` devreye girer)*

### Derleme Adımları
```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

### Çalıştırma
```bash
# Masaüstü Qt6 Arayüzü (Windows) — önce build_ui.bat ile derleyin
deploy_and_run.bat

# Konsol Motoru (Headless)
./build/farmeye_engine webcam:0
```

### Yemlik ve suluk bölgeleri
`config/cameras.json` içinde her kameraya görüntüye oranla (0-1) `[x, y, genişlik, yükseklik]` verilir. Bölge yazılmazsa o kamerada süre ölçülmez. Depodaki değerler örnektir, kamera açısına göre ayarlanmalıdır.
```json
"feedRoi": [0.12, 0.35, 0.76, 0.47],
"waterRoi": [0.05, 0.55, 0.30, 0.40]
```

### Testler
```bash
cmake -B build -G Ninja -DFARMEYE_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

---

## ⚠️ Bilinen Sınırlamalar
- Davranış kuralları yapay hareketlerle test edildi; gerçek çiftlikte doğruluğu **henüz ölçülmedi**.
- Yatma, inek önce ayakta görülürse algılanır. Başka bir ineğin arkasında kalan kutu yanıltabilir.
- İnek numaraları oturuma özeldir; kadrajdan uzun süre çıkan inek yeni numara alır.
- Kalıcı kişi kimliği yüz tanıma değildir, üst gövdenin renk dağılımına dayanır; kıyafet değişirse karışabilir.
- Arkadan görünen inek nadiren "başka canlı" sayılabilir; kalabalık ahırda arkada veya demirlerin ardında kalan inekler hâlâ kaçırılabilir.
- Çıkarım CPU üzerinde, 4 kamerada kamera başına yaklaşık 1–2 FPS çalışır (bilgisayara göre değişir).

---

## 👨‍💻 Geliştirici

**Kadir Duyan**  
GitHub: [@Kadirduyan](https://github.com/Kadirduyan)
