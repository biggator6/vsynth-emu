// The VC-2's eight mic settings in their file: see Vc2MicStore.h (v806).  Checked against rom.4's own reads of the same
// records by xt_vc2patch (Vc2MicStoreCheck.cpp).
#include "Vc2MicStore.h"
#include "Vc2Params.h"
#include <algorithm>
#include <cstring>

namespace {
constexpr int kNameFirst = 0x4f7;                         // [FW] Name 1
constexpr int kHeader = 0x30, kRecord = 0x1d;             // [FW 0x89343bb0] the file's bytes before its first record; one's
constexpr size_t kKindAt = 0x10, kCountAt = 0x23;         // the chunk's name; its count of records, the last of its bytes
constexpr char kKind[] = "SLTaVC_2";
constexpr size_t kFileBytes = kHeader + kVc2MicSettings * kRecord;

// The file as a store: one section, a setting where a patch's store has a zone
constexpr XtPatchSectionDef kRecords[] = { { kNameFirst, Vc2MicSetting::kLast, kHeader, kRecord } };
constexpr int kNoCosm = -1;
constexpr int kGains[] = { 0x512, 0x515, 0x517 }, kFlat = 15;   // [MAN p. 25] the EQ's gains, 0 to 30, at 0 dB
const XtStoreLayout& micStore() {
    static constexpr XtStoreLayout kStore { kRecords, kNoCosm, kNoCosm, 0, vc2ParamDesc, vc2TypedDesc };
    return kStore;
}

bool isMicFile(const std::vector<uint8_t>& file) {
    return file.size() >= kFileBytes && vc2ParamDesc(kNameFirst) != nullptr
           && std::memcmp(file.data() + kKindAt, kKind, sizeof kKind - 1) == 0 && file[kCountAt] == kVc2MicSettings;
}
} // namespace

std::string vc2MicName(const std::string& typed) {
    std::string name = typed.substr(0, kVc2MicNameLength);
    std::ranges::replace_if(name, [](char c) { return c < ' ' || c > '~'; }, ' ');
    while (!name.empty() && name.back() == ' ') name.pop_back();
    return name;
}

Vc2MicSetting vc2MicFlat() {
    Vc2MicSetting s;
    for (int id = Vc2MicSetting::kFirst; id <= Vc2MicSetting::kLast; ++id)
        if (const XtParamDesc* d = vc2ParamDesc(id)) s.at(id) = static_cast<int16_t>(d->def - d->centre);
    for (const int gain : kGains) s.at(gain) = kFlat;
    return s;
}

Vc2MicBank vc2MicDefaults() {
    Vc2MicBank bank;
    for (size_t n = 0; n < bank.size(); ++n) bank[n] = { "Mic " + std::to_string(n + 1), vc2MicFlat() };
    return bank;
}

bool vc2MicRead(const std::vector<uint8_t>& file, Vc2MicBank& out) {
    if (!isMicFile(file)) return false;
    for (size_t n = 0; n < out.size(); ++n) {
        const int record = static_cast<int>(n);
        std::string name(kVc2MicNameLength, ' ');
        int id = kNameFirst;
        for (char& c : name) c = static_cast<char>(xtStoreRaw(micStore(), file, id++, record));
        out[n].name = vc2MicName(name);
        for (id = Vc2MicSetting::kFirst; id <= Vc2MicSetting::kLast; ++id)
            out[n].setting.at(id) = static_cast<int16_t>(xtStoreValue(micStore(), file, id, record));
    }
    return true;
}

bool vc2MicPut(const Vc2MicBank& bank, std::vector<uint8_t>& file) {
    if (!isMicFile(file)) return false;
    for (size_t n = 0; n < bank.size(); ++n) {
        const int record = static_cast<int>(n);
        std::string name = vc2MicName(bank[n].name);
        name.resize(kVc2MicNameLength, ' ');
        int id = kNameFirst;
        for (const char c : name) xtStoreRawPut(micStore(), file, id++, record, 0, static_cast<unsigned char>(c));
        for (id = Vc2MicSetting::kFirst; id <= Vc2MicSetting::kLast; ++id) {
            const XtParamDesc& d = *vc2ParamDesc(id);
            const int raw = std::clamp(bank[n].setting.at(id) + d.centre, d.min, d.max);
            xtStoreRawPut(micStore(), file, id, record, 0, static_cast<uint32_t>(raw));
        }
    }
    return true;
}
