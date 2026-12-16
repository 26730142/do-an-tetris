#pragma once

#include <cstddef>
#include <cstdio>
#include <fstream>
#include <map>
#include <string>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

enum Synergy { GoldRush, Bulldozer, Intuition, Meditation, Versatile, AllIn, SynergyCount };

struct Progress {
    unsigned discoveries = 0;
    unsigned achievements = 0;
    long long highScore = 0;
    long long lifetimeRows = 0;
    std::vector<long long> scoreHistory;

    void load();
    void save() const;
};

namespace progress_detail {

inline const char* savePath() {
    return "local-state.json";
}

inline bool readJsonChar(std::istream& input, char expected) {
    return (input >> std::ws).get() == expected;
}

inline bool readScoreHistory(std::istream& input, std::vector<long long>& history) {
    if (!readJsonChar(input, '[')) return false;
    if ((input >> std::ws).peek() != ']') {
        do {
            long long points;
            if (!(input >> points) || points < 0) return false;
            history.push_back(points);
            if ((input >> std::ws).peek() != ',') break;
            input.get();
        } while (true);
    }
    return readJsonChar(input, ']');
}
}

inline void Progress::load() {
    std::ifstream input(progress_detail::savePath());
    if (!progress_detail::readJsonChar(input, '{')) return;

    std::map<std::string, long long> values;
    std::vector<long long> history;
    bool hasScoreHistory = false;
    while (true) {
        std::string key;
        if (!progress_detail::readJsonChar(input, '"') || !std::getline(input, key, '"') ||
            !progress_detail::readJsonChar(input, ':')) return;

        if (key == "scoreHistory") {
            if (hasScoreHistory || !progress_detail::readScoreHistory(input, history)) return;
            hasScoreHistory = true;
        } else {
            long long value;
            if (!(input >> value) || value < 0 || !values.emplace(key, value).second) return;
        }
        if ((input >> std::ws).peek() != ',') break;
        input.get();
    }

    if (!progress_detail::readJsonChar(input, '}') || (input >> std::ws).peek() != std::char_traits<char>::eof() ||
        !values.count("highScore") || !values.count("lifetimeRows") ||
        !values.count("discoveries") || !values.count("achievements")) return;

    scoreHistory = std::move(history);
    highScore = values.at("highScore");
    lifetimeRows = values.at("lifetimeRows");
    discoveries = static_cast<unsigned>(values.at("discoveries") & ((1u << SynergyCount) - 1));
    achievements = static_cast<unsigned>(values.at("achievements") & 3u);
}

inline void Progress::save() const {
#ifdef _WIN32
    const auto processId = GetCurrentProcessId();
#else
    const auto processId = getpid();
#endif
    const std::string tempPath = std::string(progress_detail::savePath()) + "." + std::to_string(processId) + ".tmp";
    std::ofstream output(tempPath);
    output << "{\n"
           << "  \"highScore\": " << highScore << ",\n"
           << "  \"lifetimeRows\": " << lifetimeRows << ",\n"
           << "  \"discoveries\": " << discoveries << ",\n"
           << "  \"achievements\": " << achievements << ",\n"
           << "  \"scoreHistory\": [";
    for (std::size_t i = 0; i < scoreHistory.size(); ++i) {
        if (i != 0) output << ", ";
        output << scoreHistory[i];
    }
    output << "]\n}\n";
    output.close();

    if (output) {
#ifdef _WIN32
        if (MoveFileExA(tempPath.c_str(), progress_detail::savePath(), MOVEFILE_REPLACE_EXISTING)) return;
#else
        if (std::rename(tempPath.c_str(), progress_detail::savePath()) == 0) return;
#endif
    }
    std::remove(tempPath.c_str());
}
