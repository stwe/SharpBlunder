// This file is part of the SharpBlunder project.
//
// Copyright (c) 2026 stwe <https://github.com/stwe/SharpBlunder>
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.

#include <algorithm>
#include <cmath>
#include "core/Assessment.h"
#include "core/I18n.h"

namespace
{
    // The limits of the judgements, as a part of the winning chances (0.0 to 1.0): 5, 10 and 15 percentage points.
    constexpr double INACCURACY_LOSS{ 0.05 };
    constexpr double MISTAKE_LOSS{ 0.10 };
    constexpr double BLUNDER_LOSS{ 0.15 };

    // For the average loss in centipawns, every score is kept within this value (10 pawns) and so is the loss of one
    // move. A move into a mate is a big loss anyway: it must not make the average useless for the other moves.
    constexpr int SCORE_LIMIT{ 1000 };
    constexpr int LOSS_LIMIT{ 1000 };

    // The score of a game that is over, in moves. A checkmate that has been given is worth "mate in 1".
    constexpr int CHECKMATE_MOVES{ 1 };

    // The share of the winning chances that a side has: White's share, or what is left for Black.
    double ShareOf(const sg::chess::core::Score& t_whiteScore, const sg::chess::core::Color t_side)
    {
        const double white{ t_whiteScore.WhiteShare() };

        return t_side == sg::chess::core::Color::WHITE ? white : 1.0 - white;
    }

    // The score in centipawns from the point of view of a side, within the limits.
    int PawnsOf(const sg::chess::core::Score& t_whiteScore, const sg::chess::core::Color t_side)
    {
        const int centipawns{ std::clamp(t_whiteScore.Centipawns(), -SCORE_LIMIT, SCORE_LIMIT) };

        return t_side == sg::chess::core::Color::WHITE ? centipawns : -centipawns;
    }

    sg::chess::core::Color Other(const sg::chess::core::Color t_color)
    {
        return t_color == sg::chess::core::Color::WHITE ? sg::chess::core::Color::BLACK : sg::chess::core::Color::WHITE;
    }

    void Count(sg::chess::core::SideAssessment& t_side, const sg::chess::core::MoveAssessment& t_move, long& t_sum)
    {
        ++t_side.moves;
        t_sum += t_move.lossCentipawns;

        switch (t_move.judgement)
        {
        case sg::chess::core::Judgement::INACCURACY:
            ++t_side.inaccuracies;
            break;
        case sg::chess::core::Judgement::MISTAKE:
            ++t_side.mistakes;
            break;
        case sg::chess::core::Judgement::BLUNDER:
            ++t_side.blunders;
            break;
        case sg::chess::core::Judgement::NORMAL:
            break;
        }
    }
} // namespace

//-------------------------------------------------
// Judgement
//-------------------------------------------------

sg::chess::core::Judgement sg::chess::core::judge_loss(const double t_loss) noexcept
{
    if (t_loss >= BLUNDER_LOSS)
    {
        return Judgement::BLUNDER;
    }

    if (t_loss >= MISTAKE_LOSS)
    {
        return Judgement::MISTAKE;
    }

    return t_loss >= INACCURACY_LOSS ? Judgement::INACCURACY : Judgement::NORMAL;
}

const char* sg::chess::core::judgement_symbol(const Judgement t_judgement) noexcept
{
    switch (t_judgement)
    {
    case Judgement::INACCURACY:
        return "?!";
    case Judgement::MISTAKE:
        return "?";
    case Judgement::BLUNDER:
        return "??";
    case Judgement::NORMAL:
        break;
    }

    return "";
}

int sg::chess::core::judgement_nag(const Judgement t_judgement) noexcept
{
    switch (t_judgement)
    {
    case Judgement::INACCURACY:
        return 6;
    case Judgement::MISTAKE:
        return 2;
    case Judgement::BLUNDER:
        return 4;
    case Judgement::NORMAL:
        break;
    }

    return 0;
}

std::string sg::chess::core::describe_judgement(const Judgement t_judgement)
{
    switch (t_judgement)
    {
    case Judgement::INACCURACY:
        return tr("Inaccuracy");
    case Judgement::MISTAKE:
        return tr("Mistake");
    case Judgement::BLUNDER:
        return tr("Blunder");
    case Judgement::NORMAL:
        break;
    }

    return {};
}

//-------------------------------------------------
// Scores
//-------------------------------------------------

sg::chess::core::Score sg::chess::core::checkmate_score(const Color t_winner) noexcept
{
    return Score{ Score::Kind::MATE, t_winner == Color::WHITE ? CHECKMATE_MOVES : -CHECKMATE_MOVES };
}

//-------------------------------------------------
// Assessment of a game
//-------------------------------------------------

sg::chess::core::GameAssessment sg::chess::core::assess_game(const std::vector<Score>& t_scores,
                                                             const Color t_sideToMoveAtStart)
{
    GameAssessment game;
    long whiteSum{ 0 };
    long blackSum{ 0 };
    double sum[2]{};     // The accuracies of the moves of White and Black
    double inverse[2]{}; // ... and their reciprocals, for the harmonic mean

    for (std::size_t i{ 1 }; i < t_scores.size(); ++i)
    {
        const Score& before{ t_scores[i - 1] };
        const Score& after{ t_scores[i] };

        MoveAssessment move;
        move.ply = static_cast<int>(i);
        move.mover = i % 2 == 1 ? t_sideToMoveAtStart : Other(t_sideToMoveAtStart);
        move.loss = std::max(0.0, ShareOf(before, move.mover) - ShareOf(after, move.mover));
        move.lossCentipawns = std::clamp(PawnsOf(before, move.mover) - PawnsOf(after, move.mover), 0, LOSS_LIMIT);
        move.judgement = judge_loss(move.loss);

        if (move.mover == Color::WHITE)
        {
            Count(game.white, move, whiteSum);
        }
        else
        {
            Count(game.black, move, blackSum);
        }

        // The formula wants the loss in percentage points. At least 1, as the reciprocal of 0 does not exist.
        const double accuracy{ std::clamp(103.1668 * std::exp(-0.04354 * move.loss * 100.0) - 3.1669, 0.0, 100.0) };
        const std::size_t side{ move.mover == Color::WHITE ? 0u : 1u };
        sum[side] += accuracy;
        inverse[side] += 1.0 / std::max(accuracy, 1.0);

        game.moves.push_back(move);
    }

    for (const std::size_t side : { 0u, 1u })
    {
        SideAssessment& numbers{ side == 0 ? game.white : game.black };

        if (numbers.moves > 0)
        {
            numbers.accuracy = (sum[side] / numbers.moves + numbers.moves / inverse[side]) / 2.0;
        }
    }

    game.white.averageCentipawnLoss = game.white.moves > 0 ? static_cast<double>(whiteSum) / game.white.moves : 0.0;
    game.black.averageCentipawnLoss = game.black.moves > 0 ? static_cast<double>(blackSum) / game.black.moves : 0.0;

    return game;
}

std::optional<int> sg::chess::core::find_error(const GameAssessment& t_game, const int t_fromPly, const bool t_forward,
                                               const Judgement t_atLeast, const std::optional<Color> t_side)
{
    const int last{ static_cast<int>(t_game.moves.size()) };

    // A start that is outside of the game is moved to its edge, so that the search still finds the moves.
    const int start{ t_forward ? std::max(t_fromPly + 1, 1) : std::min(t_fromPly - 1, last) };

    for (int ply{ start }; ply >= 1 && ply <= last; ply += t_forward ? 1 : -1)
    {
        const MoveAssessment& move{ t_game.moves[static_cast<std::size_t>(ply) - 1] };

        if (move.judgement >= t_atLeast && (!t_side || move.mover == *t_side))
        {
            return ply;
        }
    }

    return std::nullopt;
}
