#pragma once

#include <algorithm>
#include <array>
#include <iterator>
#include <random>
#include <vector>

enum Card { Greed, DoubleScore, UnlimitedHold, Breathe, Cleanup, Blind,
            Reverse, Gamble, Rest, Steady, Skip };
enum Tier { Common, Rare, Epic, Reserve };
enum Tag { Speed = 1, Vision = 2 };

struct CardInfo {
    const char* name;
    Tier tier;
    int exclusiveTags;
    int seconds; // 0: instant, -1: permanent
    const char* effect;
};

const CardInfo cards[] = {
    {"Tham lam", Common, Speed, -1, "+1 occupied row per clear | fall speed +30%"},
    {"Nhan doi", Rare, Vision, 30, "+100% line score | next piece hidden"},
    {"Hold vo han", Rare, 0, -1, "Unlimited hold | lose the rightmost column"},
    {"Hit vao tho ra", Common, Speed, 20, "Fall speed -40% | line score -50%"},
    {"Don dep", Common, 0, 0, "Delete bottom 3 rows | add 2 garbage rows"},
    {"Mu mo", Common, Vision, 40, "+50% line score | ghost hidden"},
    {"Dao chieu", Rare, 0, 25, "Extra upward rotation kick | left/right swapped"},
    {"Cuoc lon", Epic, 0, 0, "+500 points | lose 1 level"},
    {"Nghi ngoi", Reserve, 0, 0, "+100 points"},
    {"On dinh", Reserve, 0, 15, "Fall speed -10%"},
};

bool conflicts(Card a, Card b) {
    if (cards[a].exclusiveTags & cards[b].exclusiveTags) return true;
    if (a > b) std::swap(a, b);
    return (a == UnlimitedHold && b == Breathe) || (a == Blind && b == Reverse);
}

class EffectManager {
public:
    bool active(Card card) const { return remaining[card] != 0; }
    int timeLeft(Card card) const { return remaining[card]; }

    void pick(Card card) { remaining[card] = cards[card].seconds * 1000; }

    bool tick(int ms) {
        bool expired = false;
        for (int& time : remaining) {
            if (time <= 0) continue;
            time = std::max(0, time - ms);
            expired |= time == 0;
        }
        return expired;
    }

    std::vector<Card> offer(int level, std::mt19937& rng) const {
        std::array<std::vector<Card>, 3> eligible;
        for (int i = Greed; i <= Gamble; ++i) {
            const auto card = static_cast<Card>(i);
            if (active(card) || (card == Gamble && level <= 1)) continue;
            bool blocked = false;
            for (int j = Greed; j <= Steady; ++j) {
                const auto other = static_cast<Card>(j);
                if (active(other) && conflicts(card, other)) blocked = true;
            }
            if (!blocked) eligible[cards[card].tier].push_back(card);
        }

        const int tierWeights[] = {60, 30, 10};
        std::vector<Card> result;
        while (result.size() < 3) {
            int weights[3] = {};
            for (int tier = 0; tier < 3; ++tier) {
                if (!eligible[tier].empty()) weights[tier] = tierWeights[tier];
            }
            if (weights[0] + weights[1] + weights[2] == 0) break;
            std::discrete_distribution<int> tier(std::begin(weights), std::end(weights));
            auto& options = eligible[tier(rng)];
            std::uniform_int_distribution<int> index(0, static_cast<int>(options.size()) - 1);
            const int selected = index(rng);
            result.push_back(options[selected]);
            options.erase(options.begin() + selected);
        }
        for (Card reserve : {Rest, Steady}) {
            if (result.size() < 3 && !active(reserve)) result.push_back(reserve);
        }
        result.resize(3, Skip);
        return result;
    }

    int scorePercent() const {
        return 100 + 100 * active(DoubleScore) + 50 * active(Blind)
            - (active(Blind) ? 25 : 50) * active(Breathe);
    }

    int speedPercent() const {
        return 100 + 30 * active(Greed) - 40 * active(Breathe) - 10 * active(Steady);
    }

private:
    std::array<int, Skip> remaining{};
};
