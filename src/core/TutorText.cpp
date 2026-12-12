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
#include <cstdlib>
#include <optional>
#include "core/I18n.h"
#include "core/TutorText.h"

namespace
{
    // The winning chances that a move lost, as whole percent. A move that is judged has lost at least 5 percent, but a
    // value of 0 would read badly in a sentence, so the smallest value is 1.
    int Percent(const double t_loss)
    {
        return std::max(1, static_cast<int>(std::lround(t_loss * 100.0)));
    }

    // The number of moves to a mate against the side that moved, if the score after the move is such a mate.
    std::optional<int> MateAllowed(const sg::chess::core::Score& t_after, const sg::chess::core::Color t_mover)
    {
        if (t_after.kind != sg::chess::core::Score::Kind::MATE)
        {
            return std::nullopt;
        }

        const bool againstMover{ t_mover == sg::chess::core::Color::WHITE ? t_after.value < 0 : t_after.value > 0 };

        return againstMover ? std::optional<int>{ std::abs(t_after.value) } : std::nullopt;
    }

    // The number of moves to a mate for the side that moved, if the score before the move is such a mate and the
    // move has let it go.
    std::optional<int> MateMissed(const sg::chess::core::Score& t_before, const sg::chess::core::Score& t_after,
                                  const sg::chess::core::Color t_mover)
    {
        const auto isMateFor = [t_mover](const sg::chess::core::Score& t_score)
        {
            return t_score.kind == sg::chess::core::Score::Kind::MATE
                   && (t_mover == sg::chess::core::Color::WHITE ? t_score.value > 0 : t_score.value < 0);
        };

        if (isMateFor(t_before) && !isMateFor(t_after))
        {
            return std::abs(t_before.value);
        }

        return std::nullopt;
    }
} // namespace

std::string sg::chess::core::tutor_comment(const GameAnalysis& t_analysis, const GameAssessment& t_assessment,
                                           const int t_ply, const std::string& t_playedLabel,
                                           const std::string& t_betterLabel)
{
    if (t_ply == 0)
    {
        return tr("Go through the game with the arrow keys. The tutor writes about every move.");
    }

    const MoveAssessment* move{ t_assessment.At(t_ply) };

    if (move == nullptr || t_analysis.positions.size() <= static_cast<std::size_t>(t_ply))
    {
        return {};
    }

    const Score& before{ t_analysis.positions[static_cast<std::size_t>(t_ply) - 1].score };
    const Score& after{ t_analysis.positions[static_cast<std::size_t>(t_ply)].score };
    const bool better{ !t_betterLabel.empty() };
    const int percent{ Percent(move->loss) };
    const std::optional<int> allowed{ MateAllowed(after, move->mover) };
    const std::optional<int> missed{ MateMissed(before, after, move->mover) };

    switch (move->judgement)
    {
    case Judgement::BLUNDER:
        if (allowed)
        {
            return better ? tr_format("Blunder! {} allows mate in {}. Better was {}.", t_playedLabel, *allowed,
                                      t_betterLabel)
                          : tr_format("Blunder! {} allows mate in {}.", t_playedLabel, *allowed);
        }

        if (missed)
        {
            return better ? tr_format("Blunder! {} misses a mate in {}. Better was {}.", t_playedLabel, *missed,
                                      t_betterLabel)
                          : tr_format("Blunder! {} misses a mate in {}.", t_playedLabel, *missed);
        }

        return better ? tr_format("Blunder! {} gives away about {}% of the winning chances. Better was {}.",
                                  t_playedLabel, percent, t_betterLabel)
                      : tr_format("Blunder! {} gives away about {}% of the winning chances.", t_playedLabel, percent);
    case Judgement::MISTAKE:
        return better ? tr_format("Mistake: {} loses about {}% of the winning chances. Better was {}.", t_playedLabel,
                                  percent, t_betterLabel)
                      : tr_format("Mistake: {} loses about {}% of the winning chances.", t_playedLabel, percent);
    case Judgement::INACCURACY:
        return better ? tr_format("Inaccuracy: {} is a little weaker than {} (about {}% of the winning chances).",
                                  t_playedLabel, t_betterLabel, percent)
                      : tr_format("Inaccuracy: {} gives away about {}% of the winning chances.", t_playedLabel,
                                  percent);
    case Judgement::NORMAL:
        break;
    }

    return has_better_move(t_analysis, t_ply) ? tr_format("{} is a good move.", t_playedLabel)
                                              : tr_format("{} is the best move.", t_playedLabel);
}

bool sg::chess::core::has_better_move(const GameAnalysis& t_analysis, const int t_ply)
{
    if (t_ply < 1 || static_cast<std::size_t>(t_ply) > t_analysis.moves.size()
        || t_analysis.positions.size() < static_cast<std::size_t>(t_ply))
    {
        return false;
    }

    const std::string& best{ t_analysis.positions[static_cast<std::size_t>(t_ply) - 1].best };

    return !best.empty() && best != t_analysis.moves[static_cast<std::size_t>(t_ply) - 1];
}
