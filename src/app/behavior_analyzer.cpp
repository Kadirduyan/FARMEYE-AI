#include "behavior_analyzer.h"

#include <QDateTime>
#include <algorithm>
#include <cmath>

namespace farmeye {

namespace {

constexpr double kLostSec = 10.0;      // bu kadar görünmeyen ineğin olayları kapatılır
constexpr double kFlushSec = 10.0;     // uzun olaylarda ara kayıt aralığı
constexpr double kRoiOnSec = 1.0;
constexpr double kRoiOffSec = 1.5;
constexpr double kLieOnSec = 3.0;
constexpr double kLieOffSec = 1.5;
constexpr int kRefWarmup = 6;          // referans ölçü için gereken kare
constexpr double kRefAlpha = 0.05;
constexpr double kStillSpeed = 0.15;   // gövde boyu / sn
constexpr double kStopSpeed = 0.06;
constexpr size_t kGaitWindow = 10;
constexpr double kGaitCvOn = 0.35;
constexpr double kGaitCvOff = 0.25;
constexpr int kGaitTicks = 3;

} // namespace

BehaviorAnalyzer::BehaviorAnalyzer(FarmEyeStore *store)
    : m_store(store)
    , m_session(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")))
{
}

void BehaviorAnalyzer::setWaterRoi(const QRectF &normRect)
{
    m_waterRoi = normRect;
}

void BehaviorAnalyzer::setFeedRoi(const QRectF &normRect)
{
    m_feedRoi = normRect;
}

void BehaviorAnalyzer::setEventCallback(EventCallback cb)
{
    m_callback = std::move(cb);
}

void BehaviorAnalyzer::reset()
{
    for (auto &kv : m_byTrack) {
        closeAll(kv.first, kv.second);
    }
    m_byTrack.clear();
}

bool BehaviorAnalyzer::insideRoi(float cx, float cy, float frameW, float frameH, const QRectF &norm)
{
    if (frameW <= 1 || frameH <= 1 || norm.isEmpty()) {
        return false;
    }
    const float nx = cx / frameW;
    const float ny = cy / frameH;
    return nx >= norm.left() && nx <= norm.right() && ny >= norm.top() && ny <= norm.bottom();
}

int BehaviorAnalyzer::ensureAnimal(int trackId, CowState &st)
{
    if (st.animalId <= 0 && m_store && m_store->isOpen()) {
        const QString tag = QStringLiteral("K%1-%2-INEK-%3")
                                .arg(m_cameraId + 1)
                                .arg(m_session)
                                .arg(trackId, 3, 10, QChar('0'));
        st.animalId = m_store->ensureAnimal(tag);
    }
    return st.animalId;
}

void BehaviorAnalyzer::emitEvent(int trackId, CowState &st, BehaviorEventType type, double conf,
                                 const QString &note)
{
    const int animalId = ensureAnimal(trackId, st);
    if (animalId > 0) {
        m_store->recordEvent(animalId, type, QDateTime::currentDateTime(), m_cameraId, conf, note);
    }
    if (m_callback) {
        m_callback(trackId, type, note);
    }
}

void BehaviorAnalyzer::writeDuration(int trackId, CowState &st, Timed &t, BehaviorEventType endType)
{
    const int whole = static_cast<int>(t.acc);
    if (whole < 1) {
        return;
    }
    const int animalId = ensureAnimal(trackId, st);
    if (animalId > 0) {
        m_store->applyDurationToDaily(animalId, endType, whole, QDate::currentDate());
    }
    t.acc -= whole;
}

void BehaviorAnalyzer::close(int trackId, CowState &st, Timed &t, BehaviorEventType endType, double conf,
                             const QString &endNote)
{
    if (!t.on) {
        return;
    }
    const int sec = static_cast<int>(std::lround(t.total));
    t.acc = std::round(t.acc);
    writeDuration(trackId, st, t, endType);
    emitEvent(trackId, st, endType, conf, QStringLiteral("%1 (%2 sn)").arg(endNote).arg(sec));
    t = Timed{};
}

void BehaviorAnalyzer::closeAll(int trackId, CowState &st)
{
    close(trackId, st, st.water, BehaviorEventType::DrinkEnd, 0.6, QStringLiteral("Suluktan ayrıldı"));
    close(trackId, st, st.feed, BehaviorEventType::EatEnd, 0.6, QStringLiteral("Yemlikten ayrıldı"));
    close(trackId, st, st.lie, BehaviorEventType::LieEnd, 0.6, QStringLiteral("Yatma bitti"));
    if (st.limpActive) {
        st.limpActive = false;
        emitEvent(trackId, st, BehaviorEventType::LimpEnd, 0.0, QStringLiteral("Takip sona erdi"));
    }
}

void BehaviorAnalyzer::step(int trackId, CowState &st, Timed &t, bool now, double dt, double onDelay,
                            double offDelay, BehaviorEventType startType, BehaviorEventType endType,
                            double conf, const QString &startNote, const QString &endNote)
{
    if (now == t.on) {
        // Kısa süreli kopma titremeydi: davranış sürmüş sayılır
        if (t.on) {
            t.acc += t.pending + dt;
            t.total += t.pending + dt;
            if (t.acc >= kFlushSec) {
                writeDuration(trackId, st, t, endType);
            }
        }
        t.pending = 0;
        return;
    }
    t.pending += dt;
    if (t.pending < (t.on ? offDelay : onDelay)) {
        return;
    }
    if (t.on) {
        close(trackId, st, t, endType, conf, endNote);
    } else {
        t.on = true;
        t.acc = t.total = t.pending; // bekleme süresi de davranışa dahil
        t.pending = 0;
        emitEvent(trackId, st, startType, conf, startNote);
    }
}

void BehaviorAnalyzer::updateGait(int trackId, CowState &st, double relSpeed, double dt)
{
    if (relSpeed < kStopSpeed) {
        // Durup kalkmak topallık değildir → pencereyi sıfırla
        st.speeds.clear();
        st.irregular = 0;
        st.stopped += dt;
        if (st.limpActive && st.stopped >= 3.0) {
            st.limpActive = false;
            emitEvent(trackId, st, BehaviorEventType::LimpEnd, 0.0, QStringLiteral("Yürüyüş bitti"));
        }
        return;
    }
    st.stopped = 0;
    st.speeds.push_back(relSpeed);
    if (st.speeds.size() > kGaitWindow) {
        st.speeds.erase(st.speeds.begin());
    }
    if (st.speeds.size() < kGaitWindow) {
        return;
    }

    double mean = 0;
    for (double s : st.speeds) {
        mean += s;
    }
    mean /= static_cast<double>(st.speeds.size());
    double var = 0;
    for (double s : st.speeds) {
        var += (s - mean) * (s - mean);
    }
    var /= static_cast<double>(st.speeds.size());
    const double cv = mean > 0 ? std::sqrt(var) / mean : 0.0;

    if (!st.limpActive) {
        st.irregular = (mean > kStillSpeed && cv > kGaitCvOn) ? st.irregular + 1 : 0;
        if (st.irregular >= kGaitTicks) {
            st.limpActive = true;
            emitEvent(trackId, st, BehaviorEventType::LimpStart, cv,
                      QStringLiteral("Topallık şüphesi: yürüyüş düzensiz, gözle kontrol edin"));
        }
    } else if (cv < kGaitCvOff) {
        st.limpActive = false;
        st.irregular = 0;
        emitEvent(trackId, st, BehaviorEventType::LimpEnd, cv, QStringLiteral("Yürüyüş düzeldi"));
    }
}

void BehaviorAnalyzer::update(int cameraId, int frameW, int frameH, const std::vector<Track> &tracks,
                              double dtSec)
{
    if (!m_store || !m_store->isOpen() || dtSec <= 0) {
        return;
    }
    m_cameraId = cameraId;
    const double dt = (std::min)(dtSec, 3.0);

    for (auto &kv : m_byTrack) {
        kv.second.missing += dt;
    }

    for (const Track &t : tracks) {
        if (t.kind != ObjectKind::Cow) {
            continue;
        }
        CowState &st = m_byTrack[t.id];
        const bool gap = st.missing > dt * 1.5; // arada kare kaçtı: hız güvenilmez
        st.missing = 0;

        const float w = (std::max)(1.f, t.x2 - t.x1);
        const float h = (std::max)(1.f, t.y2 - t.y1);
        const float cx = 0.5f * (t.x1 + t.x2);
        const float cy = 0.5f * (t.y1 + t.y2);
        const double aspect = w / h;

        // Hız, gövde boyuna göre: kameraya uzaklıktan etkilenmesin
        double relSpeed = 0;
        const bool hasSpeed = st.hasPrev && !gap;
        if (hasSpeed) {
            relSpeed = std::hypot(cx - st.prevCx, cy - st.prevCy) / dt / std::sqrt(double(w) * h);
        }
        st.prevCx = cx;
        st.prevCy = cy;
        st.hasPrev = true;

        // --- Yatma: sabit en-boy eşiği yandan ayakta duran ineği de yakalar, bu yüzden
        //     ineğin kendi ayaktaki ölçüsüyle karşılaştırılır ---
        const bool refReady = st.refCount >= kRefWarmup;
        const bool still = relSpeed < kStillSpeed;
        bool lieNow = false;
        if (refReady) {
            lieNow = st.lie.on ? (h < 0.85 * st.refH && aspect > 1.10 * st.refAspect)
                               : (still && h < 0.72 * st.refH && aspect > 1.25 * st.refAspect);
        }
        const bool lowering = refReady && still && h < 0.92 * st.refH && aspect > 1.06 * st.refAspect;
        if (!st.lie.on && !lowering) {
            if (!refReady) {
                st.refH = (st.refH * st.refCount + h) / (st.refCount + 1);
                st.refAspect = (st.refAspect * st.refCount + aspect) / (st.refCount + 1);
                ++st.refCount;
            } else {
                st.refH += kRefAlpha * (h - st.refH);
                st.refAspect += kRefAlpha * (aspect - st.refAspect);
            }
        }
        step(t.id, st, st.lie, lieNow, dt, kLieOnSec, kLieOffSec, BehaviorEventType::LieStart,
             BehaviorEventType::LieEnd, 0.6, QStringLiteral("Yatma algılandı"),
             QStringLiteral("Ayağa kalktı"));

        // --- Su / yem ROI ---
        const float fw = static_cast<float>(frameW);
        const float fh = static_cast<float>(frameH);
        step(t.id, st, st.water, insideRoi(cx, cy, fw, fh, m_waterRoi), dt, kRoiOnSec, kRoiOffSec,
             BehaviorEventType::DrinkStart, BehaviorEventType::DrinkEnd, 0.6,
             QStringLiteral("Suluk bölgesinde"), QStringLiteral("Suluktan ayrıldı"));
        step(t.id, st, st.feed, insideRoi(cx, cy, fw, fh, m_feedRoi), dt, kRoiOnSec, kRoiOffSec,
             BehaviorEventType::EatStart, BehaviorEventType::EatEnd, 0.6,
             QStringLiteral("Yemlik bölgesinde"), QStringLiteral("Yemlikten ayrıldı"));

        // --- Topallık şüphesi (prototip) ---
        if (gap) {
            st.speeds.clear();
            st.irregular = 0;
        } else if (hasSpeed && !st.lie.on) {
            updateGait(t.id, st, relSpeed, dt);
        }
    }

    // Uzun süredir görünmeyenler: olayları kapat, süreleri yaz
    for (auto it = m_byTrack.begin(); it != m_byTrack.end();) {
        if (it->second.missing > kLostSec) {
            closeAll(it->first, it->second);
            it = m_byTrack.erase(it);
        } else {
            ++it;
        }
    }
}

} // namespace farmeye
