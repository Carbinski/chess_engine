#pragma once

struct TaperedScore {
    int midgame = 0;
    int endgame = 0;

    constexpr TaperedScore& operator+=(const TaperedScore& other) {
        midgame += other.midgame;
        endgame += other.endgame;
        return *this;
    }

    constexpr TaperedScore& operator-=(const TaperedScore& other) {
        midgame -= other.midgame;
        endgame -= other.endgame;
        return *this;
    }

    constexpr TaperedScore operator-() const {
        return {-midgame, -endgame};
    }

    friend constexpr TaperedScore operator+(TaperedScore lhs, const TaperedScore& rhs) {
        lhs += rhs;
        return lhs;
    }

    friend constexpr TaperedScore operator-(TaperedScore lhs, const TaperedScore& rhs) {
        lhs -= rhs;
        return lhs;
    }
};
