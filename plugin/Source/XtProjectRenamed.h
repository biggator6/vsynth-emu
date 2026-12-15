#pragma once
// A project's source with some of its files renamed, and copied under other names, at the edges of the load's naming
// and numbering rules (v608, XT_FILES_MAIN only; XtProjectLoadCheck.cpp loads it by rom.2 against the model): a number
// and a '_', a name with dots, longer than 12 characters, empty, with spaces before it; numbers past the project's, of
// four digits, of 0; another extension after the file's; two files at one number, alike in the list's first 16
// characters of their names or not, or but for their letters' case; a wave of the other project's kind at a number the
// project has, first and last by its name (a .w00 link, which the links' walk takes first, and a .wav); and an empty
// wave of the project's kind, alone and first at a number (a .w00 the XT holds nameless, a .wav that ends the load);
// and (v609, for the project edits' check, XtProjectEditCheck.cpp) a "._" file a Mac leaves in each folder.  Its
// table is kNameEdits (XtProjectRenamed.cpp).
#ifdef XT_FILES_MAIN
#include "XtProject.h"
#include <map>
#include <set>
#include <string>
#include <vector>

class XtProjectRenamed final : public XtProjectSource {
public:
    // `source`'s files edited by kNameEdits; an edit that copies the other project's file takes it from `other` (none:
    // that edit is passed over).  Both must outlive this.
    XtProjectRenamed(const XtProjectSource& source, const XtProjectSource* other);
    std::vector<XtProjectEntry> list(const std::string& folder) const override;
    std::vector<uint8_t> read(const std::string& folder, const std::string& file) const override;

private:
    // Where a renamed or copied file's bytes are: a source and the file's own name there; none for an empty file
    struct Origin {
        const XtProjectSource* from = nullptr;
        std::string file;
        uintmax_t bytes = 0;
    };
    const XtProjectSource& s;
    std::map<std::string, std::set<std::string>> gone;                  // by folder: the files renamed away
    std::map<std::string, std::map<std::string, Origin>> made;          // by folder: each new name, and its origin
};
#endif
