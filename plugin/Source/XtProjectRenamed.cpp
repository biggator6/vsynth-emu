// A project's source with files renamed and copied at the load's rules' edges: see XtProjectRenamed.h (v608).
#ifdef XT_FILES_MAIN
#include "XtProjectRenamed.h"
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace {
// What an edit makes of its file: the file renamed, a copy beside it, or an empty file of that name beside it
enum class How { rename, copy, empty };
// Where the file comes from: this project, or the other one
enum class From { here, other };
// One edit: the file at `number` in `folder` (the first, as the load meets it) given name `name`, a '*' in it the
// file's own extension
struct NameEdit {
    std::string_view folder;
    int number;
    std::string_view name;
    How how;
    From from;
};
// The edges: each rule's (HARDWARE_FIRMWARE.md {#project-load}), the patches' and the waves' alike where both have one.
// The image's waves are links, Emu_test.prj's (001 … 006) .wav files: an edge of the walks' order is made in each
constexpr NameEdit kNameEdits[] = {
    { "Patch", 1, "001_Under score*", How::rename, From::here },        // a number and a '_'
    { "Patch", 2, "002 dots.in.name*", How::rename, From::here },       // cut at its last '.' in 12 characters
    { "Patch", 3, "003 ThisNameIsLonger*", How::rename, From::here },   // 12 characters kept
    { "Patch", 4, "004 *", How::rename, From::here },                   // no name: saved "004_"
    { "Patch", 5, "005   lead*", How::rename, From::here },             // spaces before it, kept
    { "Patch", 6, "600 Past512*", How::rename, From::here },            // past the project's numbers
    { "Patch", 7, "0007 Four*", How::rename, From::here },              // four digits: no number
    { "Patch", 8, "000 Zero*", How::rename, From::here },               // number 0
    { "Patch", 10, "009 Another*", How::copy, From::here },             // a second file at 9
    { "Patch", 10, "010 Sam_B_middle_end1*", How::rename, From::here }, // two at 10, alike in the list's 16
    { "Patch", 11, "010 Sam_A_middle_end2*", How::copy, From::here },   //   characters: its order isn't the names'
    { "Patch", 12, "012 x*.bak", How::rename, From::here },             // another extension after the file's
    { "Patch", 13, "013 b first*", How::rename, From::here },           // two at 13 told apart by the case of
    { "Patch", 14, "013 B second*", How::copy, From::here },            //   their letters, which the list ignores
    { "Patch", 15, "._015 hidden*", How::copy, From::here },            // a Mac's beside a file it copied (v609)
    { "Wave", 1, "001_Under score*", How::rename, From::here },
    { "Wave", 2, "002 dots.in.name*", How::rename, From::here },
    { "Wave", 3, "003 *", How::rename, From::here },
    { "Wave", 4, "1004 Big*", How::rename, From::here },
    { "Wave", 6, "005 zzz*", How::copy, From::here },
    { "Wave", 7, "007 Sam_B_middle_end1*", How::rename, From::here },
    { "Wave", 8, "007 Sam_A_middle_end2*", How::copy, From::here },
    { "Wave", 2, "._002 hidden*", How::copy, From::here },
    { "Wave", 1, "009 !first*", How::copy, From::other },   // the other's kind at 9, first by its name: a link
    { "Wave", 1, "005 ~last*", How::copy, From::other },    //   the links' walk takes first, last by its name
    { "Wave", 1, "990 empty*", How::empty, From::here },    // an empty file of the project's kind (a link the XT
    { "Wave", 6, "006 !empty*", How::empty, From::here },   //   holds nameless, a .wav that ends the load): alone,
    { "Wave", 5, "005 !empty*", How::empty, From::here },   //   first at a number, and first but for a link there
};

// The file the load meets first at `number` in `folder`; nullptr for none
const std::string* fileAt(const XtProject& project, std::string_view folder, int number) {
    if (folder == "Patch") {
        const XtProjectPatch* p = xtProjectPatchAt(project, number);
        return p ? &p->file : nullptr;
    }
    const XtProjectWave* w = xtProjectWaveAt(project, number);
    return w ? &w->file : nullptr;
}

// `name` with its '*' the extension of `file`
std::string named(std::string_view name, const std::string& file) {
    std::string out(name);
    if (const size_t star = out.find('*'); star != std::string::npos)
        out.replace(star, 1, std::filesystem::path(file).extension().string());
    return out;
}

uintmax_t sizeOf(const XtProjectSource& source, const std::string& folder, const std::string& file) {
    const std::vector<XtProjectEntry> entries = source.list(folder);
    const auto at = std::ranges::find(entries, file, &XtProjectEntry::name);
    return at != entries.end() ? at->bytes : 0;
}
} // namespace

XtProjectRenamed::XtProjectRenamed(const XtProjectSource& source, const XtProjectSource* other) : s(source) {
    const XtProject here = xtProjectRead(source);
    const XtProject there = other ? xtProjectRead(*other) : XtProject {};
    for (const NameEdit& e : kNameEdits) {
        const bool fromOther = e.from == From::other;
        const XtProjectSource* from = fromOther ? other : &source;
        const std::string* file = from ? fileAt(fromOther ? there : here, e.folder, e.number) : nullptr;
        if (!file) continue;
        const std::string folder(e.folder);
        if (e.how == How::rename) gone[folder].insert(*file);
        made[folder][named(e.name, *file)] = e.how == How::empty ? Origin {}
                                                                 : Origin { from, *file, sizeOf(*from, folder, *file) };
    }
}

std::vector<XtProjectEntry> XtProjectRenamed::list(const std::string& folder) const {
    std::vector<XtProjectEntry> entries = s.list(folder);
    if (const auto g = gone.find(folder); g != gone.end())
        std::erase_if(entries, [&g](const XtProjectEntry& e) { return g->second.contains(e.name); });
    if (const auto m = made.find(folder); m != made.end())
        for (const auto& [name, origin] : m->second) entries.push_back({ name, origin.bytes });
    return entries;
}

std::vector<uint8_t> XtProjectRenamed::read(const std::string& folder, const std::string& file) const {
    if (const auto m = made.find(folder); m != made.end())
        if (const auto at = m->second.find(file); at != m->second.end())
            return at->second.from ? at->second.from->read(folder, at->second.file) : std::vector<uint8_t> {};
    return s.read(folder, file);
}
#endif
