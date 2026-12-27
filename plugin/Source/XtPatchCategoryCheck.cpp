// xt_files' Patch Category (v738; XtPatchCategory.h), XT_FILES_MAIN only, against rom.2's own routines on the disk
// image's patches as its bank: the category it reads of each number (0x894807b0) against the file's own; the PATCH
// List's search (0x893cd650) for each of the sixteen, the numbers it lists; and the window's buttons (0x893b4950), the
// value each sets and the short name it draws, which the button's own must begin as.  And each category given
// to a patch and written: its file reads as it, and given its own again it is the patch it was, byte for byte.
#ifdef XT_FILES_MAIN
#include "XtFiles.h"
#include "XtFirmware.h"
#include "XtFwPatchMachine.h"
#include "XtPatchCategory.h"
#include <algorithm>
#include <cctype>
#include <cstdio>

namespace {
constexpr uint32_t kCategoryOf = 0x894807b0, kListButton = 0x893cd650, kNameButton = 0x893b4950;
constexpr uint32_t kFirstListButton = 11, kFirstNameButton = 12;   // [FW] No Assign's in each window
constexpr uint32_t kListed = 0x8996bbcc, kListedCount = 0x898604f4;   // [FW] the numbers listed, halfwords
constexpr uint32_t kValueOf = 0x8937ce90, kSetValue = 0x8937ced0, kDrawText = 0x8932cad0;
// [FW] what the search tells its window: how many rows, "none", and a page's drawing
constexpr uint32_t kRows = 0x89348510, kNone = 0x89348530, kDrawPage = 0x893cdbc0;
constexpr uint32_t kAsk = xtfw::kSamp, kSaid = xtfw::kSamp + 0x100;   // a read's words, and its answer
constexpr uint32_t kWindow = xtfw::kSamp + 0x200, kList = xtfw::kSamp + 0x400, kTable = xtfw::kSamp + 0x600;

constexpr int kStackPointer = 15;

struct CategoryTally {
    long reads = 0, lists = 0, buttons = 0, names = 0, given = 0;
    long wrong() const { return reads + lists + buttons + names + given; }
};

void silence(Sh4& s) { s.ret(0); }

// The search's window: its list at +0x20, whose table (+0x3c) has a row's choosing at +0x20, kNone here
void layWindow(Sh4& c) {
    c.wr32(kWindow + 0x20, kList);
    c.wr32(kList + 0x3c, kTable);
    c.wr32(kTable + 0x18, 0);
    c.wr32(kTable + 0x20, kNone);
    for (const uint32_t silent : { kValueOf, kRows, kNone, kDrawPage }) c.hook(silent, silence);
}

std::vector<int> listedBy(Sh4& c, int category) {
    const uint32_t button = kFirstListButton + static_cast<uint32_t>(category);
    if (!c.call(kListButton, { kWindow, button }, xtfw::kStack)) return {};
    std::vector<int> numbers;
    for (uint32_t k = 0; k < c.rd16(kListedCount); ++k) numbers.push_back(static_cast<int>(c.rd16(kListed + 2 * k)));
    return numbers;
}

int categoryOf(Sh4& c, int number) {
    constexpr int kFailed = -1;
    c.wr16(kAsk + 4, 1);
    c.wr16(kAsk + 6, static_cast<uint16_t>(number));
    return c.call(kCategoryOf, { kAsk, kSaid }, xtfw::kStack) ? static_cast<int>(c.rd8(kSaid)) : kFailed;
}

// Whether `name` starts as the short name's first word does, its letters in either case ("PAD\nSTRING", "Pad/Strings")
bool startsAs(const std::string& name, const std::string& brief) {
    constexpr size_t kLetters = 3;   // "RHY" and "PAD" are whole words' starts
    const std::string word = brief.substr(0, std::min(kLetters, brief.find('\n')));
    return !word.empty() && name.size() >= word.size()
           && std::equal(word.begin(), word.end(), name.begin(), [](unsigned char a, unsigned char b) {
                  return std::toupper(a) == std::toupper(b);
              });
}

std::string textAt(Sh4& c, uint32_t at) {
    std::string text;
    while (const auto letter = static_cast<char>(c.rd8(at++))) text += letter;
    return text;
}

void checkButtons(Sh4& c, CategoryTally& t) {
    const std::vector<std::string> names = xtPatchCategoryNames();
    std::vector<uint32_t> set;
    std::string drawn;
    c.hook(kSetValue, [&set](Sh4& s) {
        set = { s.r[5], s.rd32(s.r[kStackPointer]) };   // the value the fifth argument, on the stack
        s.ret(0);
    });
    c.hook(kDrawText, [&drawn](Sh4& s) {
        drawn = textAt(s, s.r[4]);
        s.ret(0);
    });
    t.names += names.size() != static_cast<size_t>(kXtPatchCategories);
    for (int category = 0; category < static_cast<int>(names.size()); ++category) {
        const auto value = static_cast<uint32_t>(category);
        set.clear();
        const bool ran = c.call(kNameButton, { kWindow, kFirstNameButton + value }, xtfw::kStack);
        t.buttons += !ran || set != std::vector<uint32_t> { kXtPatchCategoryId, value };
        const std::string& name = names[static_cast<size_t>(category)];
        t.names += category == 0 ? !drawn.empty() || name != "No Assign" : !startsAs(name, drawn);
    }
}

// `store` given each category and written, then its own again
void checkGiven(const std::vector<uint8_t>& store, CategoryTally& t) {
    const int own = xtPatchCategory(store);
    std::vector<uint8_t> turned = store, itself;   // the store as each rewrite leaves it
    const bool written = xtFwPatchRewrite(turned, {}, itself);
    t.given += !written;
    for (int category = 0; category < kXtPatchCategories; ++category) {
        std::vector<uint8_t> given, back;
        const bool ok = xtFwPatchRewrite(turned, xtPatchCategorySets(category), given)
                        && xtFwPatchRewrite(turned, xtPatchCategorySets(own), back);
        t.given += !ok || xtPatchCategoryOfFile(given.data(), given.size()) != category || back != itself;
    }
}
} // namespace

int xtPatchCategoryCheck(const XtDiskImage& disk) {
    std::vector<std::vector<uint8_t>> stores;
    std::vector<int> own;
    for (const XtDiskImage::Entry& e : disk.list("Internal.prj/Patch")) {
        const std::vector<uint8_t> bytes = disk.read(e);
        stores.push_back(xtPatchStoreOf(bytes));
        own.push_back(xtPatchCategoryOfFile(bytes.data(), bytes.size()));
    }
    std::string why;
    const auto m = stores.empty() ? nullptr : xtFwPatchMachine(stores.front(), &why);
    if (!m || !xtFwPutBank(m->cpu, stores, &why)) {
        std::printf("patch category: %s\n", why.c_str());
        return 1;
    }
    Sh4& c = m->cpu;
    CategoryTally t;
    const int count = static_cast<int>(stores.size());
    for (int k = 0; k < count; ++k) t.reads += categoryOf(c, k + 1) != own[static_cast<size_t>(k)];
    layWindow(c);
    int filled = 0;
    for (int category = 0; category < kXtPatchCategories; ++category) {
        std::vector<int> numbers;
        for (int k = 0; k < count; ++k)
            if (own[static_cast<size_t>(k)] == category) numbers.push_back(k + 1);
        t.lists += listedBy(c, category) != numbers;
        filled += !numbers.empty();
    }
    checkButtons(c, t);
    checkGiven(stores.front(), t);
    std::printf("patch category: %d patches, %ld read otherwise than rom.2's; %d categories (%d of them with patches), "
                "%ld listed otherwise than the PATCH List's; %ld buttons set another, %ld named otherwise; "
                "%ld given and written otherwise\n",
                count, t.reads, kXtPatchCategories, filled, t.lists, t.buttons, t.names,
                t.given);
    return t.wrong() != 0;
}
#endif
