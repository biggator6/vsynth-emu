// The XT's system update, V-SynthXT.rom: see XtUpdateFile.h (v743).
#include "XtUpdateFile.h"
#include "XtFiles.h"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <numeric>

namespace {
constexpr char kModel[] = "MI004   ";           // the XT's, before every part of the update
constexpr size_t kFirstRow = 16, kRowBytes = 16;
constexpr uint32_t kPhysical = 0x1fffffff;      // an SH-4 address less its area's bits
constexpr uint32_t kDriveTable = 0x8070001c;    // [FW 0x8948ab40] path, start and the address of its size
constexpr uint32_t kNoMore = 0xffffffff;
constexpr uint32_t kMostFiles = 4096, kLongestPath = 256, kLargestFile = 1u << 20;

// The file's own numbers have their high byte first; the flash's words are the CPU's, low byte first
uint32_t bigWord(const uint8_t* p) {
    return std::accumulate(p, p + 4, 0u, [](uint32_t v, uint8_t b) { return v << 8 | b; });
}
} // namespace

bool XtUpdateFile::open(const std::string& path, std::string* why) {
    sections_.clear();
    std::ifstream f(path, std::ios::binary);
    data_.assign(std::istreambuf_iterator<char>(f), {});
    if (data_.size() < kFirstRow + kRowBytes || std::memcmp(data_.data(), kModel, sizeof kModel - 1) != 0)
        return xtfile::fail(why, "not the V-Synth XT's update");
    size_t end = data_.size();   // the rows end where the first section begins
    for (size_t at = kFirstRow; at + kRowBytes <= end; at += kRowBytes) {
        const uint32_t to = bigWord(&data_[at]), bytes = bigWord(&data_[at + 4]);
        const uint32_t sum = bigWord(&data_[at + 8]) >> 16, from = bigWord(&data_[at + 12]);
        if (from == 0) continue;   // a section the update leaves blank
        if (from >= data_.size() || bytes > data_.size() - from) return xtfile::fail(why, "the update is cut short");
        const uint32_t is = std::accumulate(data_.begin() + from, data_.begin() + from + bytes, 0u) & 0xffff;
        if (is != sum) return xtfile::fail(why, "a part of the update is damaged: its sum is wrong");
        sections_[to & kPhysical] = { from, bytes };
        end = std::min(end, static_cast<size_t>(from));
    }
    return !sections_.empty() || xtfile::fail(why, "the update holds nothing");
}

std::vector<uint8_t> XtUpdateFile::read(uint32_t at, uint32_t bytes) const {
    std::vector<uint8_t> out;
    for (at &= kPhysical; out.size() < bytes;) {
        const auto next = sections_.upper_bound(at);
        if (next == sections_.begin()) return {};
        const auto& [base, section] = *std::prev(next);
        if (at - base >= section.bytes) return {};
        const size_t take = std::min<size_t>(bytes - out.size(), section.bytes - (at - base));
        const auto from = data_.begin() + static_cast<std::ptrdiff_t>(section.from + (at - base));
        out.insert(out.end(), from, from + static_cast<std::ptrdiff_t>(take));
        at += static_cast<uint32_t>(take);
    }
    return out;
}

uint32_t XtUpdateFile::word(uint32_t at) const {
    const std::vector<uint8_t> b = read(at, 4);
    if (b.empty()) return kNoMore;
    return std::accumulate(b.rbegin(), b.rend(), 0u, [](uint32_t v, uint8_t x) { return v << 8 | x; });
}

std::string XtUpdateFile::text(uint32_t at) const {
    std::string s;
    while (s.size() < kLongestPath) {
        const std::vector<uint8_t> c = read(at++, 1);
        if (c.empty() || c[0] == 0) break;
        s += static_cast<char>(c[0]);
    }
    return s;
}

std::vector<XtUpdateFile::File> XtUpdateFile::drive() const {
    constexpr uint32_t kRow = 12;
    std::vector<File> files;
    for (uint32_t row = kDriveTable; files.size() < kMostFiles && word(row) != kNoMore; row += kRow) {
        const uint32_t bytes = word(word(row + 8));
        if (bytes > kLargestFile) break;   // not the drive's table
        files.push_back({ text(word(row)), word(row + 4), bytes });
    }
    return files;
}
