// VSynthEmuRomTest's checks of what the VC-2's PCM OSC shows of its wave (v704; Vc2WaveShown.h, UiVc2PcmDisplay.h), on
// the waves this process's start loaded, against the disk image's own files read apart from rom.4 ([COR] wlflib.py):
// - every Wave Number up to kNumbers: a wave where a link file of Internal.vc2's Wave folder names the number, its name
//   that file's name's first 12 characters, the trailing spaces gone; none elsewhere;
// - each wave's sample at C4 and velocity 127 as the index's splits choose it (the first wave split whose upper
//   velocity isn't below the note's, then the first of its map's whose upper key isn't): its stream in the bank read by
//   xtWaveRead, its type and channels the shown ones, and a LITE's or a SOLO's frames the shown frames over its whole
//   RDAC blocks, which the two decoders end apart (VC2_VOCAL_DESIGNER.md, "The wave reader, run"); a BACKING's none;
// - the display: the name over a picture once the library is loaded, the load's status while it isn't, a number with no
//   wave and a BACKING wave said, each with no picture, and what it's made from moving with the number and the library.
#include "RomWavesTest.h"
#include "../Source/UiVc2PcmDisplay.h"
#include "../Source/Vc2BootFiles.h"
#include "../Source/Vc2WavesInUse.h"
#include "../Source/XtPresetWaves.h"
#include <algorithm>
#include <charconv>
#include <cstdio>
#include <map>
#include <ranges>
#include <span>

using xtfile::le32;

namespace {
constexpr uint16_t kNumbers = 1024;   // the Wave Numbers asked, from 0: past the link files' 1…58 and rom.4's 128
constexpr const char* kWaveFolder = "A:\\Internal.vc2\\Wave\\";
constexpr int kRdacBlock = 16;   // [FW] frames an RDAC block: the decoders' last part block (up to 15 frames) apart
constexpr int kBacking = 3;      // [FW] the vpsc type whose band 0 is a residual, not its audio
constexpr const char* kNotTaken = "no disk image taken";   // the load's status before a disk image is taken
// [FW] the characters of a link's name a record keeps (rom.4's reader, +0x58): the check's own, apart from
// Vc2WaveStore.h's kVc2RecordNameMost, so a wrong count there shows
constexpr size_t kKeptChars = 12;
// [COR] the index (wlflib.py): a section's entry 16 bytes each from +0x40, its place at +4, the waves' first, the
// maps' second; at a section's place its count, its entries' place from it and their size (8: an index of each one's
// place from the section and its size); a wave's and a map's 16-character name, then 4-byte and 6-byte splits, the
// upper velocity or key first, the map's or the sample's number at +2 or +4; the samples' third, each a 32-byte path and
// its kind, the type rom.4 plays it as (a SOLO-encoded stream of kind 0 plays as LITE: VC2_VOCAL_DESIGNER.md, "The
// sample bank, loaded")
constexpr size_t kSectionsAt = 0x40, kSectionBytes = 16, kNameBytes = 16, kIndexed = 8, kSamples = 2, kKindAt = 32;
struct SplitForm {
    size_t section, bytes, numberAt;
};
constexpr SplitForm kWaveSplits { 0, 4, 2 }, kMapSplits { 1, 6, 4 };
constexpr int kPictureWide = 300, kPictureHigh = 120, kRedOver = 100;   // a display painted, and its colour's pixels

// Entry n (from 1) of a section of the index: its bytes, none past the section
std::span<const uint8_t> entryOf(const std::vector<uint8_t>& ix, size_t section, uint32_t n) {
    const uint32_t at = le32(&ix[kSectionsAt + kSectionBytes * section + 4]);
    const uint32_t count = le32(&ix[at]), place = le32(&ix[at + 4]), size = le32(&ix[at + 8]);
    if (n == 0 || n > count) return {};
    if (size != kIndexed) return { &ix[at + place + size * (n - 1)], size };
    const uint8_t* pair = &ix[at + place + kIndexed * (n - 1)];
    return { &ix[at + le32(pair)], le32(pair + 4) };
}

// The number the first split of entry n names whose upper byte isn't below `value` (wlflib.py's `chosen`), 0 for none
uint16_t chosen(const std::vector<uint8_t>& ix, SplitForm f, uint32_t n, uint8_t value) {
    const std::span<const uint8_t> e = entryOf(ix, f.section, n);
    const auto at = [&](size_t k) { return kNameBytes + f.bytes * k; };
    const auto splits = std::views::iota(size_t { 0 }, e.size() < kNameBytes ? 0 : (e.size() - kNameBytes) / f.bytes);
    const auto k = std::ranges::find_if(splits, [&](size_t s) { return value <= e[at(s)]; });
    if (k == splits.end()) return 0;
    return static_cast<uint16_t>(e[at(*k) + f.numberAt] | e[at(*k) + f.numberAt + 1] << 8);
}

std::string trimmed(std::string s) {
    s.erase(s.find_last_not_of(' ') + 1);
    return s;
}

// Each Wave Number a link file names: the index's wave it links and its name as the record keeps it
std::map<uint16_t, XtWaveLink> linksOf(const Vc2BootFiles& files) {
    std::map<uint16_t, XtWaveLink> out;
    std::vector<Vc2BootEntry> entries;
    files.folder(kWaveFolder, entries);
    for (const Vc2BootEntry& e : entries) {
        uint16_t number = 0;
        std::vector<uint8_t> bytes;
        if (std::from_chars(e.name.data(), e.name.data() + e.name.size(), number).ptr == e.name.data()) continue;
        if (!files.file(kWaveFolder + e.name, bytes)) continue;
        if (auto link = xtWaveLinkRead(bytes.data(), bytes.size())) {
            link->name = trimmed(link->name.substr(0, kKeptChars));
            out[number] = *link;
        }
    }
    return out;
}

struct Tally {
    long names = 0, none = 0, pictures = 0, frames = 0, unlike = 0, partBlocks = 0, undrawn = 0;
    uint16_t backing = 0;   // a Wave Number whose sample is BACKING's
};

// Wave Number n's shown sample against its stream in the bank, as the index's splits choose it
void sampleAgrees(TestChecks& check, const Vc2DiskBootFiles& files, const XtWaveLink& link, uint16_t n,
                  const Vc2WaveShown& shown, Tally& t) {
    const std::vector<std::string> paths = vc2IndexSamplePaths(files.index());
    const uint16_t map = chosen(files.index(), kWaveSplits, (uint32_t)link.number, Vc2PcmDisplay::kVelocity);
    const uint16_t sample = chosen(files.index(), kMapSplits, map, Vc2PcmDisplay::kKey);
    const std::span<const uint8_t> stream =
        sample < paths.size() ? vc2BankStream(files.bank(), paths[sample]) : std::span<const uint8_t> {};
    const std::span<const uint8_t> entry = entryOf(files.index(), kSamples, sample);
    const std::optional<int> kind = entry.size() > kKindAt ? std::optional<int>(entry[kKindAt]) : std::nullopt;
    XtWaveFile f;
    const std::string said = "Wave Number " + std::to_string(n) + "'s sample " + std::to_string(sample);
    check(!stream.empty() && xtWaveRead(stream.data(), stream.size(), f) && kind,
          said + " should read from the bank, its kind from the index");
    check(shown.sample && kind == shown.type && shown.channels == f.channels,
          said + ": shown type " + std::to_string(shown.type) + ", " + std::to_string(shown.channels)
              + " channels, against the index's kind " + (kind ? std::to_string(*kind) : "none") + " and the stream's "
              + std::to_string(f.channels));
    if (kind == kBacking) {
        check(shown.frames.empty(), said + " is BACKING, its band 0 a residual: no frames should be shown");
        ++t.undrawn;
        t.backing = n;
        return;
    }
    const size_t whole = (size_t)(f.frames / kRdacBlock * kRdacBlock * f.channels);
    check(shown.frames.size() == f.pcm.size() && f.pcm.size() >= whole,
          said + ": " + std::to_string(shown.frames.size()) + " samples shown, the stream's "
              + std::to_string(f.pcm.size()));
    if (shown.frames.size() < whole || f.pcm.size() < whole) return;
    t.unlike += std::ranges::count_if(std::views::iota(size_t { 0 }, whole),
                                      [&](size_t i) { return shown.frames[i] != f.pcm[i]; });
    t.frames += (long)whole;
    t.partBlocks += whole < f.pcm.size() ? 1 : 0;
    ++t.pictures;
}

// The pixels of a display painted for a number that are its colour's, red
long paintedRed(Vc2PcmDisplay& d, uint16_t number) {
    juce::Image image(juce::Image::RGB, kPictureWide, kPictureHigh, true);
    {
        juce::Graphics g(image);
        d.paint(g, image.getBounds(), number, juce::String(number), juce::Colours::red);
    }
    long red = 0;
    for (int y = 0; y < kPictureHigh; ++y)
        for (int x = 0; x < kPictureWide; ++x) {
            const juce::Colour c = image.getPixelAt(x, y);
            red += c.getRed() > c.getGreen() + kRedOver && c.getRed() > c.getBlue() + kRedOver ? 1 : 0;
        }
    return red;
}

// The display's words, picture and state: Wave Number `number` named `name`, a number with none, the BACKING wave at
// `backing`, and the same display with no library loaded
void displayChecks(TestChecks& check, const std::string& name, uint16_t number, uint16_t backing) {
    Vc2PcmDisplay shown;
    const Vc2PcmDisplay::Words named = shown.words(number, juce::String(number));
    const PluginWaveView* view = shown.view(number);
    check(named.title.contains(name) && named.note.isEmpty() && view != nullptr && !view->columns.empty(),
          "Wave Number " + std::to_string(number) + "'s display should name \"" + name + "\" over its picture: \""
              + named.title.toStdString() + "\", \"" + named.note.toStdString() + "\"");
    const Vc2PcmDisplay::Words none = shown.words(kNumbers, juce::String(kNumbers));
    check(none.note.contains("No wave") && shown.view(kNumbers) == nullptr,
          "a number with no wave should say so, with no picture: \"" + none.note.toStdString() + "\"");
    const Vc2PcmDisplay::Words band = shown.words(backing, juce::String(backing));
    check(band.note.contains("BACKING") && shown.view(backing) == nullptr,
          "the BACKING wave should say why it has no picture: \"" + band.note.toStdString() + "\"");
    Vc2PcmDisplay unloaded(Vc2PcmDisplay::Source { [] { return std::shared_ptr<const Vc2LoadedWaves>(); },
                                                   [] { return std::string(kNotTaken); } });
    const Vc2PcmDisplay::Words waiting = unloaded.words(number, juce::String(number));
    check(waiting.note.contains(kNotTaken) && unloaded.view(number) == nullptr,
          "with no library loaded the display should say the load's status: \"" + waiting.note.toStdString() + "\"");
    check(shown.state(number) != shown.state(backing) && shown.state(number) != unloaded.state(number),
          "what the display is made from should move with the number and the library");
    const long drawn = paintedRed(shown, number), blank = paintedRed(unloaded, number);
    check(drawn > 0 && blank == 0, "the picture should be painted in the OSC's colour, and none with no library: "
                                       + std::to_string(drawn) + " and " + std::to_string(blank) + " pixels");
}

// v810: a session's library taking another's place under a wave drawn, which is to be drawn again
void changedChecks(TestChecks& check, uint16_t number) {
    std::shared_ptr<const Vc2LoadedWaves> waves = vc2WavesShared();
    Vc2PcmDisplay shown(Vc2PcmDisplay::Source { [&waves] { return waves; }, [] { return std::string(kNotTaken); } });
    const bool had = shown.view(number) != nullptr;
    const juce::String drawn = shown.state(number);
    waves = std::make_shared<const Vc2LoadedWaves>();
    check(had && shown.state(number) != drawn, "another library loaded should have the wave drawn again");
    check(shown.view(number) == nullptr, "and drawn from it: none at this number");
}
} // namespace

void wavesShown(TestChecks& check, const juce::File& rom) {
    const Vc2LoadedWaves* w = vc2Waves();
    XtDiskImage image;
    const juce::File disk = rom.getSiblingFile("V-SynthXTDiskImage.bin.0.bin");
    check(w != nullptr && image.open(disk.getFullPathName().toStdString()),
          "the waves should be loaded, and the disk image read, for the PCM display's checks");
    if (w == nullptr) return;
    const Vc2DiskBootFiles files(image);
    const std::map<uint16_t, XtWaveLink> links = linksOf(files);
    Tally t;
    for (uint16_t n = 0; n <= kNumbers; ++n) {
        const std::optional<Vc2WaveShown> shown = vc2WaveShown(*w, n, Vc2PcmDisplay::kKey, Vc2PcmDisplay::kVelocity);
        const auto link = links.find(n);
        if (link == links.end()) {
            check(!shown, "Wave Number " + std::to_string(n) + " has no link file: no wave should show");
            t.none += shown ? 0 : 1;
            continue;
        }
        check(shown && shown->name == link->second.name, "Wave Number " + std::to_string(n) + " should show \""
                                                             + link->second.name + "\": \""
                                                             + (shown ? shown->name : "none") + "\"");
        if (!shown) continue;
        ++t.names;
        sampleAgrees(check, files, link->second, n, *shown, t);
    }
    check(!links.empty() && t.unlike == 0 && t.backing != 0,
          std::to_string(t.unlike) + " frames unlike the bank's, " + std::to_string(links.size())
              + " link files, BACKING at " + std::to_string(t.backing));
    std::printf("PCM display: %ld names of %zu link files, none at %ld numbers without; %ld pictures, %ld frames, %ld "
                "unlike, %ld with a last part block; %ld BACKING undrawn\n",
                t.names, links.size(), t.none, t.pictures, t.frames, t.unlike, t.partBlocks, t.undrawn);
    if (!links.empty()) displayChecks(check, links.begin()->second.name, links.begin()->first, t.backing);
    if (!links.empty()) changedChecks(check, links.begin()->first);
}
