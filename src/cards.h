#pragma once

#include <algorithm>
#include <array>
#include <iterator>
#include <random>
#include <utility>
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

inline const CardInfo& cardInfo(Card card) {
    static const CardInfo catalog[] = {
        {"Tham lam", Common, Speed, -1,
         "Xóa thêm 1 hàng có khối sau mỗi lượt xóa hàng | Tốc độ rơi tăng 30%"},
        {"Nhân đôi", Rare, Vision, 30,
         "Điểm xóa hàng gấp đôi | Ẩn khối kế tiếp"},
        {"Giữ khối vô hạn", Rare, 0, -1,
         "Đổi khối giữ không giới hạn | Mất cột ngoài cùng bên phải"},
        {"Hít vào thở ra", Common, Speed, 20,
         "Tốc độ rơi giảm 40% | Điểm xóa hàng giảm 50%"},
        {"Dọn dẹp", Common, 0, 0,
         "Xóa 3 hàng dưới cùng | Thêm 2 hàng rác"},
        {"Mù mờ", Common, Vision, 40,
         "Điểm xóa hàng tăng 50% | Ẩn bóng khối"},
        {"Đảo chiều", Rare, 0, 25,
         "Cho phép dịch lên thêm khi xoay khối | Đảo điều khiển trái/phải"},
        {"Cược lớn", Epic, 0, 0,
         "Cộng 500 điểm | Giảm 1 cấp"},
        {"Nghỉ ngơi", Reserve, 0, 0,
         "Cộng 100 điểm"},
        {"Ổn định", Reserve, 0, 15,
         "Tốc độ rơi giảm 10%"},
    };
    return catalog[card];
}

inline bool conflicts(Card a, Card b) {
    if (cardInfo(a).exclusiveTags & cardInfo(b).exclusiveTags) return true;
    if (a > b) std::swap(a, b);
    return (a == UnlimitedHold && b == Breathe) || (a == Blind && b == Reverse);
}

class EffectManager {
public:
    bool active(Card card) const { return remaining[card] != 0; }
    int timeLeft(Card card) const { return remaining[card]; }

    void pick(Card card) { remaining[card] = cardInfo(card).seconds * 1000; }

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
            if (!blocked) eligible[cardInfo(card).tier].push_back(card);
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
