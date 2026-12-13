#pragma once

#include "InferenceEngine.h"

#include <string>

namespace farmeye {

enum class ObjectKind {
    Ignore = 0,
    Cow,         // hedef hayvan (inek)
    Human,       // insan
    OtherAnimal  // başka hareket eden canlı
};

struct ClassifiedDetection : public Detection {
    ObjectKind kind = ObjectKind::Ignore;
    std::string labelTr; // "inek" / "insan" / "başka canlı"
};

ObjectKind classifyCoco(int classId);
std::string kindToTurkish(ObjectKind kind);

// Ignore olanları at; diğerlerini ClassifiedDetection yap.
std::vector<ClassifiedDetection> applyClassPolicy(const std::vector<Detection> &dets);

// Telefon ekranı / iç içe yüz: küçük insan kutusu büyük insanın içindeyse at.
std::vector<ClassifiedDetection> suppressNestedHumans(const std::vector<ClassifiedDetection> &dets);

// Genel (COCO) tespitlere özel inek modelinin sonuçlarını ekler.
// Özel model tek sınıflıdır ve köpeği de "inek" sanabilir; bu yüzden insan/başka canlı
// kutusuyla çakışırsa genel modelin kararı geçerlidir.
std::vector<ClassifiedDetection> mergeCowModel(const std::vector<ClassifiedDetection> &general,
                                               const std::vector<Detection> &cowDets);

} // namespace farmeye
