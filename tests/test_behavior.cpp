// BehaviorAnalyzer + FarmEyeStore + mergeCowModel testleri (kamera/model gerektirmez).
// Yapay kutu hareketleri kullanır; gerçek çiftlik doğruluğunu ÖLÇMEZ.
#include "app/behavior_analyzer.h"
#include "app/farmeye_store.h"
#include "engine/class_policy.h"
#include "tracking/tracker.h"

#include <QCoreApplication>
#include <QTemporaryDir>
#include <cmath>
#include <functional>
#include <iostream>
#include <map>
#include <thread>

using namespace farmeye;

namespace {

struct Box { float cx, cy, w, h; bool visible = true; };
struct Result {
    std::map<BehaviorEventType, int> count;
    int water = 0, eat = 0, lie = 0, animals = 0;
    double limp = 0;
};

int g_failed = 0;

void check(bool ok, const std::string &name)
{
    std::cout << (ok ? "[OK]   " : "[HATA] ") << name << "\n";
    if (!ok) {
        ++g_failed;
    }
}

Result simulate(const QString &dir, const QString &name, int frames, const std::function<Box(int)> &at)
{
    Result r;
    FarmEyeStore store(dir + QStringLiteral("/") + name + QStringLiteral(".db"));
    BehaviorAnalyzer behavior(&store);
    behavior.setWaterRoi(QRectF(0.05, 0.55, 0.30, 0.40));
    behavior.setFeedRoi(QRectF(0.65, 0.55, 0.30, 0.40));
    behavior.setEventCallback([&](int, BehaviorEventType t, const QString &) { ++r.count[t]; });
    Tracker tracker(0.25f, 60);
    for (int i = 0; i < frames; ++i) {
        const Box b = at(i);
        std::vector<ClassifiedDetection> dets;
        if (b.visible) {
            ClassifiedDetection d;
            d.x1 = b.cx - b.w / 2; d.x2 = b.cx + b.w / 2;
            d.y1 = b.cy - b.h / 2; d.y2 = b.cy + b.h / 2;
            d.kind = ObjectKind::Cow;
            dets.push_back(d);
        }
        behavior.update(0, 1920, 1080, tracker.update(dets), 0.5);
    }
    behavior.reset(); // "Duraklat" / kapanış
    int events = 0;
    for (const auto &a : store.listAnimals()) {
        ++r.animals;
        const auto d = store.dailyFor(a.id, QDate::currentDate());
        if (d) {
            r.water += d->waterSec; r.eat += d->eatSec; r.lie += d->sleepSec;
            r.limp = (std::max)(r.limp, d->limpScoreMax);
        }
        events += store.eventsForAnimal(a.id, QDate::currentDate(), QDate::currentDate()).size();
    }
    int raised = 0;
    for (const auto &kv : r.count) {
        raised += kv.second;
    }
    check(events == raised, name.toStdString() + ": her olay veritabanina yazildi (" + std::to_string(events) + ")");
    return r;
}

bool near(int value, int expected) { return std::abs(value - expected) <= 2; }

ClassifiedDetection det(float x1, float y1, float x2, float y2, ObjectKind k, float s)
{
    ClassifiedDetection d;
    d.x1 = x1; d.y1 = y1; d.x2 = x2; d.y2 = y2; d.kind = k; d.score = s;
    return d;
}

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir tmp;
    qputenv("FARMEYE_DATA_ROOT", tmp.path().toUtf8());
    const QString dir = tmp.path();
    using T = BehaviorEventType;

    auto r = simulate(dir, "yemlik", 80, [](int i) {
        return i < 60 ? Box{1500, 800, 250, 260} : Box{1500 - (i - 59) * 30.f, 800 - (i - 59) * 20.f, 250, 260};
    });
    check(r.animals == 1 && r.count[T::EatStart] == 1 && r.count[T::EatEnd] == 1, "yemlik: bir giris, bir cikis");
    check(r.eat >= 29 && r.eat <= 37, "yemlik: sure ~30 sn + cikis yolu (" + std::to_string(r.eat) + ")");
    check(r.water == 0, "yemlik: suluk suresi yok");

    r = simulate(dir, "suluk", 40, [](int) { return Box{400, 800, 250, 260}; });
    check(near(r.water, 20) && r.count[T::DrinkEnd] == 1, "suluk: durdurulunca sure kaybolmuyor (" + std::to_string(r.water) + ")");

    r = simulate(dir, "titreme", 60, [](int i) { return Box{i % 2 ? 1240.f : 1255.f, 800, 250, 260}; });
    check(r.count[T::EatStart] <= 1, "yemlik sinirinda titreme olay yagdirmiyor");

    r = simulate(dir, "yandan_ayakta", 120, [](int) { return Box{960, 300, 400, 240}; });
    check(r.count[T::LieStart] == 0, "yandan ayakta duran inek yatiyor sayilmiyor");

    r = simulate(dir, "donen", 80, [](int i) { return i < 30 ? Box{960, 300, 220, 250} : Box{960, 300, 420, 245}; });
    check(r.count[T::LieStart] == 0, "arkadan yana donen inek yatiyor sayilmiyor");

    r = simulate(dir, "yatma", 110, [](int i) {
        if (i < 30) return Box{960, 300, 380, 250};
        if (i < 90) return Box{960, 345, 400, 150};
        return Box{960, 300, 380, 250};
    });
    check(r.count[T::LieStart] == 1 && r.count[T::LieEnd] == 1 && near(r.lie, 30),
          "yatip kalkan inek (" + std::to_string(r.lie) + " sn)");

    r = simulate(dir, "kaybolan", 80, [](int i) { return Box{1500, 800, 250, 260, i < 40}; });
    check(r.count[T::EatEnd] == 1 && near(r.eat, 20), "kadrajdan cikan inegin suresi yaziliyor (" + std::to_string(r.eat) + ")");

    r = simulate(dir, "duzgun", 80, [](int i) { return Box{250 + i * 20.f + (i % 3 - 1) * 2.f, 300, 250, 240}; });
    check(r.count[T::LimpStart] == 0, "duzgun yuruyus topallik degil");

    r = simulate(dir, "dur_kalk", 90, [](int i) {
        return Box{250 + (i / 12) * 120.f + (std::min)(i % 12, 6) * 20.f, 300, 250, 240};
    });
    check(r.count[T::LimpStart] == 0, "dur-kalk yuruyus topallik degil");

    r = simulate(dir, "aksak", 60, [](int i) { return Box{250 + (i / 2) * 50.f + (i % 2) * 40.f, 300, 250, 240}; });
    check(r.count[T::LimpStart] == 1 && r.limp > 0.35, "duzensiz yuruyus topallik suphesi uretiyor");

    {
        // Uygulamadaki durum: depo arayüz thread'inde açılır, inference thread'inden yazılır
        FarmEyeStore store(dir + QStringLiteral("/thread.db"));
        std::thread worker([&] {
            const int id = store.ensureAnimal(QStringLiteral("T1"));
            store.recordEvent(id, T::EatStart);
        });
        worker.join();
        const auto animals = store.listAnimals();
        check(animals.size() == 1
                  && store.eventsForAnimal(animals[0].id, QDate::currentDate(), QDate::currentDate()).size() == 1,
              "baska thread'den yazilan kayit okunuyor");
    }

    Detection c;
    c.classId = 19; c.score = 0.9f; c.x1 = 10; c.y1 = 10; c.x2 = 110; c.y2 = 110;
    check(mergeCowModel({}, {c}).size() == 1, "birlestirme: genel modelin kacirdigi inek ekleniyor");
    auto m = mergeCowModel({det(12, 12, 112, 108, ObjectKind::OtherAnimal, 0.5f)}, {c});
    check(m.size() == 1 && m[0].kind == ObjectKind::OtherAnimal, "birlestirme: kopek inege donusmuyor");
    m = mergeCowModel({det(12, 12, 112, 108, ObjectKind::Cow, 0.4f)}, {c});
    check(m.size() == 1 && m[0].score > 0.8f, "birlestirme: ayni inek iki kez sayilmiyor");

    // COCO: 0 = insan, 19 = inek
    const auto policy = applyClassPolicy({{0, 0, 50, 90, 0.40f, 0}, {60, 0, 99, 90, 0.60f, 0}, {0, 0, 50, 90, 0.30f, 19}});
    check(policy.size() == 2 && policy[0].kind == ObjectKind::Human && policy[0].score > 0.5f
              && policy[1].kind == ObjectKind::Cow,
          "esik: zayif insan tespiti atiliyor, inek kaliyor");

    std::cout << (g_failed ? "BASARISIZ: " + std::to_string(g_failed) : std::string("TUM TESTLER GECTI")) << "\n";
    return g_failed ? 1 : 0;
}
