#pragma once

#include "engine/class_policy.h"
#include "app/farmeye_store.h"
#include "tracking/tracker.h"

#include <QRectF>
#include <QString>
#include <functional>
#include <map>
#include <vector>

namespace farmeye {

// Bir kameradaki inek track'lerinden davranış çıkarır → FarmEyeStore.
// YOLO sınıfı değil, kutu geometrisine dayalı sezgisel kurallar:
//   - Yemlik/suluk: kutu merkezi ROI içinde
//   - Yatma: kutu, AYNI ineğin ayaktaki ölçüsüne göre belirgin alçalıp yatıklaşır ve durur
//   - Topallık şüphesi (prototip): kesintisiz yürürken hız düzensizliği
// Her kamera için ayrı bir örnek kullanılır (track ID'leri kameraya özeldir).
class BehaviorAnalyzer {
public:
    using EventCallback =
        std::function<void(int trackId, BehaviorEventType type, const QString &detail)>;

    explicit BehaviorAnalyzer(FarmEyeStore *store);

    // Suluk / yemlik bölgeleri (normalize 0-1). Boş bırakılan bölge izlenmez.
    void setWaterRoi(const QRectF &normRect);
    void setFeedRoi(const QRectF &normRect);
    void setEventCallback(EventCallback cb);

    // Her inference tick'inde çağır; dtSec = bu kameranın önceki tick'inden geçen gerçek süre.
    void update(int cameraId, int frameW, int frameH, const std::vector<Track> &tracks, double dtSec);

    // Açık davranışları kapatır, süreleri yazar ve durumu temizler (durdurma / kapanış).
    void reset();

private:
    // Titremeye dayanıklı aç/kapa durumu
    struct Timed {
        bool on = false;
        double pending = 0; // durum değişimi ne kadardır isteniyor
        double acc = 0;     // henüz günlük özete yazılmamış süre
        double total = 0;   // bu olayın toplam süresi
    };

    struct CowState {
        int animalId = 0;
        double missing = 0;
        float prevCx = 0, prevCy = 0;
        bool hasPrev = false;

        Timed water;
        Timed feed;
        Timed lie;

        // Ayaktaki referans ölçü
        int refCount = 0;
        double refH = 0;
        double refAspect = 0;

        // Yürüyüş düzeni
        std::vector<double> speeds;
        int irregular = 0;
        double stopped = 0;
        bool limpActive = false;
    };

    int ensureAnimal(int trackId, CowState &st);
    void emitEvent(int trackId, CowState &st, BehaviorEventType type, double conf, const QString &note);
    void step(int trackId, CowState &st, Timed &t, bool now, double dt, double onDelay, double offDelay,
              BehaviorEventType startType, BehaviorEventType endType, double conf,
              const QString &startNote, const QString &endNote);
    void close(int trackId, CowState &st, Timed &t, BehaviorEventType endType, double conf,
               const QString &endNote);
    void closeAll(int trackId, CowState &st);
    void writeDuration(int trackId, CowState &st, Timed &t, BehaviorEventType endType);
    void updateGait(int trackId, CowState &st, double relSpeed, double dt);
    static bool insideRoi(float cx, float cy, float frameW, float frameH, const QRectF &norm);

    FarmEyeStore *m_store = nullptr;
    EventCallback m_callback;
    int m_cameraId = 0;
    QString m_session; // tracker ID'leri her oturumda 1'den başlar; kayıtlar karışmasın
    QRectF m_waterRoi;
    QRectF m_feedRoi;
    std::map<int, CowState> m_byTrack; // tracker id → state
};

} // namespace farmeye
