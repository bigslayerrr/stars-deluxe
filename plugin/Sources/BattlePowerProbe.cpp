#include "BattlePowerProbe.hpp"

namespace OneScreen
{
    bool IsMegaStone(u16 item)
    {
        // Gengarite ... Latiosite, then Swampertite ... Diancite and Cameruptite ... Beedrillite
        // (765 Prison Bottle and 766 Mega Cuff are not stones).
        return (item >= 656 && item <= 685) || (item >= 752 && item <= 764) || (item >= 767 && item <= 770);
    }

    BattlePowerHint MakePowerHint(u16 species, u16 item, bool listed, u8 listZ, u8 moveCount)
    {
        BattlePowerHint h;
        h.megaStone = IsMegaStone(item);
        h.burstReady = species == 800 && item == UltranecroziumZ;
        h.zListed = listed;
        const u8 slots = moveCount >= 4 ? 0x0F : (u8)((1u << moveCount) - 1);
        h.zMask = listed ? (u8)(listZ & slots) : 0;
        return h;
    }

    static Sample ToSample(const BattlePowerPixel &p) { return Sample{ p.r, p.g, p.b }; }
    // ProbeBattleZSlots' gold test for one pixel.
    static bool IsGold(const Sample &p)
    {
        return p.r >= 180 && p.g >= 140 && p.b < 135 && p.r > p.b + 80 && p.g > p.b + 60;
    }

    BattlePowerRead ReadBattlePower(const Match::Source &src, const BattlePowerHint &hint, bool tolerant,
                                    BattlePower previous, bool burstAllowed)
    {
        BattlePowerRead out;
        for (unsigned i = 0; i < 16; ++i)
        {
            const auto &p = BattlePowerPoints[i / 8][i % 8];
            const Sample s = Match::At(src, p.x, p.y);
            out.pixels[i] = { s.r, s.g, s.b };
        }
        for (unsigned i = 0; i < 12; ++i)
        {
            const Sample s = Match::At(src, BattleBurstPoints[i].x, BattleBurstPoints[i].y);
            out.burst[i] = { s.r, s.g, s.b };
        }
        BattlePowerPixel rows[12];
        for (unsigned i = 0; i < 12; ++i)
        {
            const auto &p = BattleZPoints[i / 3][i % 3];
            const Sample s = Match::At(src, p.x, p.y);
            rows[i] = { s.r, s.g, s.b };
        }

        if (!tolerant)
        {
            // The old probe, unchanged.
            out.power = ProbeBattlePower(out.pixels, previous);
            out.zScore = BattleZScore(out.pixels);
            out.zStrong = out.zScore >= 6;
            if (out.power == BattlePower::None
                && (ProbeBattleBurst(out.burst) || (burstAllowed && ProbeBattleBurstLoose(out.burst))))
                out.power = BattlePower::Burst;
            out.zRows = ProbeBattleZSlots(rows);
            return out;
        }

        // Tolerant: each point anywhere in a 5x5 window (radius 2 at 1x).
        const int r = 2;
        for (unsigned i = 0; i < 8; ++i)
        {
            const auto &p = BattlePowerPoints[0][i];
            // The Mega plate is white: every channel 200+ (blue 185+: the first point reads
            // 255,255,235), which a darker GPU or a blur toward the plate's symbol keeps.
            out.megaScore += Match::InRangeAt(src, p.x, p.y, Sample{ 200, 200, 185 }, Sample{ 255, 255, 255 }, r);
            const auto &q = BattlePowerPoints[1][i];
            out.zScore += Match::NearAt(src, q.x, q.y, ToSample(BattlePowerReference[1][i]), 32, r);
        }
        // The Burst diamond by shape: a light grey-to-white outline (a 2 px line blurred by a
        // filter keeps about 2/3 of its brightness: 140+), a near-black inside.
        for (unsigned i = 0; i < 12; ++i)
        {
            const auto &p = BattleBurstPoints[i];
            out.burstScore += i < 6 ? Match::InRangeAt(src, p.x, p.y, Sample{ 140, 140, 140 }, Sample{ 255, 255, 255 }, r)
                                    : Match::InRangeAt(src, p.x, p.y, Sample{ 0, 0, 0 }, Sample{ 60, 60, 60 }, r);
        }
        const bool zListed = hint.zListed && hint.zMask != 0;
        out.zStrong = out.zScore >= 6 || (zListed && out.zScore >= 4);
        if (out.megaScore >= 8 || (hint.megaStone && out.megaScore >= 6))
            out.power = BattlePower::Mega;
        else if (out.zStrong || (out.zScore >= 3 && previous == BattlePower::Z))
            out.power = BattlePower::Z;
        else if (ProbeBattleBurst(out.burst) || out.burstScore >= 12
                 || ((burstAllowed || hint.burstReady) && out.burstScore >= (hint.burstReady ? 9u : 10u)))
            out.power = BattlePower::Burst;

        if (zListed)
        {
            out.zRows = hint.zMask;
            out.zRowsFromState = true;
        }
        else
        {
            // Pixel fallback: a gold row anywhere in each point's window, 2 of 3.
            for (unsigned row = 0; row < 4; ++row)
            {
                unsigned gold = 0;
                for (unsigned col = 0; col < 3; ++col)
                {
                    const auto &p = BattleZPoints[row][col];
                    bool any = false;
                    for (int dy = -r; dy <= r && !any; dy++)
                        for (int dx = -r; dx <= r && !any; dx++)
                        {
                            Sample s;
                            any = src.read(src.ctx, p.x + dx, p.y + dy, s) && IsGold(s);
                        }
                    gold += any;
                }
                if (gold >= 2) out.zRows |= (u8)(1u << row);
            }
        }
        return out;
    }
}
