// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.45 (Phase 87): the PLAYER's crash safety. While a take is not saved it is kept as a whole MIDI file in the
// config folder, recovery/take-<pid>-<instance>.mid, written to a .tmp first and then renamed over it, so a crash
// leaves the last whole file. At start the files whose program no longer runs are offered back. JUCE-free.
#pragma once
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <system_error>
#include <vector>

namespace lmw::recovery
{

namespace fs = std::filesystem;

inline std::string fileName(long pid, int instance)
{
    return "take-" + std::to_string(pid) + "-" + std::to_string(instance) + ".mid";
}

// The pid in "take-<pid>-<instance>.mid"; -1 when the name is not one of ours.
inline long pidOf(const std::string& name)
{
    long pid = -1;
    int instance = -1;
    char tail[8] = {};
    if (std::sscanf(name.c_str(), "take-%ld-%d.%7s", &pid, &instance, tail) != 3)
    {
        return -1;
    }
    return std::string(tail) == "mid" && pid > 0 && instance >= 0 ? pid : -1;
}

// Writes `bytes` to `file` as a whole: first `file`.tmp, then renamed over `file`. False on an error.
inline bool writeWhole(const fs::path& file, const std::string& bytes)
{
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    auto tmp = file;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out)
        {
            return false;
        }
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        out.flush();
        if (!out)
        {
            return false;
        }
    }
    fs::rename(tmp, file, ec);
    return !ec;
}

inline void remove(const fs::path& file)
{
    std::error_code ec;
    fs::remove(file, ec);
    auto tmp = file;
    tmp += ".tmp";
    fs::remove(tmp, ec);
}

struct Found
{
    fs::path file;
    long pid = -1;
    fs::file_time_type when{};
};

// The take files in `dir` whose program is gone (alive(pid) false), newest first.
inline std::vector<Found> orphans(const fs::path& dir, const std::function<bool(long)>& alive)
{
    std::vector<Found> out;
    std::error_code ec;
    if (!fs::is_directory(dir, ec))
    {
        return out;
    }
    for (const auto& entry : fs::directory_iterator(dir, ec))
    {
        const auto name = entry.path().filename().string();
        const long pid = pidOf(name);
        if (pid < 0 || !entry.is_regular_file(ec) || alive(pid))
        {
            continue;
        }
        out.push_back({entry.path(), pid, fs::last_write_time(entry.path(), ec)});
    }
    std::sort(out.begin(), out.end(),
              [](const Found& a, const Found& b)
              {
                  return a.when > b.when;
              });
    return out;
}

inline std::string readAll(const fs::path& file)
{
    std::ifstream in(file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

}  // namespace lmw::recovery
