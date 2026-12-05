#pragma once
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <future>
#include <string>
#include <system_error>

// The folder a run takes away as it ends at once (TestChecks::endHere), past the destructor of the TestAppDir that
// made it (v662): its app folder, named by TestAppDir as the run starts; empty for none
inline std::filesystem::path& testFolderToRemove() {
    static std::filesystem::path folder;
    return folder;
}

// A planted error's run (mutate_panel.py sets TEST_STOP_AT_FIRST, v660): the first failure ends the program, so a caught
// plant's run takes no longer than its first failed check, and that check is its last line on stderr.  Read once.
inline bool testStopsAtFirst() {
    static const bool stops = std::getenv("TEST_STOP_AT_FIRST") != nullptr;
    return stops;
}

// A test's checks, each counted, a failure said on stderr after the test's name.  `summary` is the last line.
struct TestChecks {
    const char* name;
    int count = 0, failed = 0;
    void operator()(bool ok, const std::string& what) {
        ++count;
        if (ok) return;
        ++failed;
        if (testStopsAtFirst()) endHere(what);
        std::fprintf(stderr, "%s: %s\n", name, what.c_str());
    }
    // `what` said as a failure, the last line, and the program ended with 1 at once, past every destructor: the run's
    // app folder taken away first, as its own destructor would have (v662)
    [[noreturn]] void endHere(const std::string& what) const {
        std::fprintf(stderr, "%s: %s\n", name, what.c_str());
        std::fflush(nullptr);
        std::error_code ignored;   // a folder that won't go is no reason to keep the run
        if (!testFolderToRemove().empty()) std::filesystem::remove_all(testFolderToRemove(), ignored);
        std::_Exit(1);
    }
    int summary(const std::string& also = {}) const {   // `also`, said after the count
        std::printf("%s: %d/%d checks hold%s%s\n", name, count - failed, count, also.empty() ? "" : "; ", also.c_str());
        return failed ? 1 : 0;
    }
    // What `run` gives, if it comes back within `limit`.  If it doesn't, `what` is said as a failure and the program
    // exits 1 at once: a call that doesn't come back can't be stopped, and its future would wait for it.
    template <class Run>
    auto within(std::chrono::seconds limit, const std::string& what, Run run) {
        auto result = std::async(std::launch::async, run);
        if (result.wait_for(limit) != std::future_status::ready) endHere(what);
        return result.get();
    }
};
