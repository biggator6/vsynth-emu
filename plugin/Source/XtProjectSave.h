#pragma once
// A project written to a folder (v609; research/LIBRARIAN_PLAN.md {#lib-model}, the librarian's save): its own files,
// then its Patch and Wave folders' (each a project's source gives, an XtProjectEdit's above all: a file no edit touched
// as it was read, a patch an edit set a value in as rom.2's writer wrote it).  The project is written whole beside
// where it goes and put there only once complete.  No JUCE.  Not for the audio thread.
#include "XtProject.h"
#include <filesystem>
#include <string>

// `project` written into a new folder `folder` (Save As): false (and why), and no folder made, for a folder already
// there, two files of one folder whose names differ in their letters' case alone, or a write that fails
bool xtProjectSaveAs(const XtProjectSource& project, const std::filesystem::path& folder, std::string* why = nullptr);
// `project` written over the project in `folder` (Save): written beside it as Save As writes, then put in its place,
// the folder as it was kept beside it as "<its name>.before" (d-28, proposed: an earlier one is replaced); false (and
// why), and `folder` as it was, if a step fails
bool xtProjectSave(const XtProjectSource& project, const std::filesystem::path& folder, std::string* why = nullptr);
