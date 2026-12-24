#pragma once
// The menus that take the whole picture (Party, Summary, Bag, PC boxes, Pokedex), at every shape the host's picture
// can have: 5:3 (aspect off), 16:10, 2:1, a 19.5:9 phone and 21:9. Included by their *_styled_test.cpp
// after `struct Box`, `s_raw` and `CHECK`. What a screen looks like on 16:9 is the measure:
//   - the background and every veil cover the whole picture, side to side and top to bottom
//   - what stands at a side of the 16:9 picture stands at the real side
//   - all else keeps its size on a wider picture and stays inside; on a narrower one all of it shrinks alike
[[maybe_unused]] static const float PictureShapes[5] = { 5.f / 3.f, 1.6f, 2.f, 19.5f / 9.f, 21.f / 9.f };
static int s_widths = 0;

// Its own small reader: what the tests' `Ops` keep differs.
struct WidthOp { u8 op = 0; Box b = {}; float size = 0.f; std::string s; };
static std::vector<WidthOp> WidthOps(void)
{
    using UI::Record::OpFillRect; using UI::Record::OpPath; using UI::Record::OpSlice; using UI::Record::OpAsset;
    using UI::Record::OpImage; using UI::Record::OpText2; using UI::Record::OpGradient;
    std::vector<WidthOp> out;
    for (size_t at = 0; at + 4 <= s_raw.size() && s_raw[at + 1] != 0; at += (size_t)s_raw[at + 1] * 4)
    {
        const u8 *d = &s_raw[at];
        const auto L = [&](size_t i) { return (float)(int16_t)(d[i] | d[i + 1] << 8) / 8.f * 4.5f; };
        const auto X = [&](size_t i) { return L(i) + 60.f; };
        WidthOp o;
        o.op = d[0];
        if (d[0] == OpFillRect || d[0] == OpSlice || d[0] == OpAsset || d[0] == OpImage || d[0] == OpGradient) o.b = { X(4), L(6), X(4) + L(8), L(6) + L(10) };
        if (d[0] == OpSlice || d[0] == OpAsset) o.s.assign((const char *)d + 20, d[3]);
        else if (d[0] == OpPath)
        {
            o.b = { 1e9f, 1e9f, -1e9f, -1e9f };
            for (int i = 0; i < (d[2] | d[3] << 8); i++)
            {
                o.b.x0 = std::min(o.b.x0, X(8 + 4 * i)); o.b.x1 = std::max(o.b.x1, X(8 + 4 * i));
                o.b.y0 = std::min(o.b.y0, L(10 + 4 * i)); o.b.y1 = std::max(o.b.y1, L(10 + 4 * i));
            }
        }
        else if (d[0] == OpText2)
        {
            o.s.assign((const char *)d + 24, d[3]);
            o.size = L(10);
            UI::Plate::Font f;
            f.size = o.size; f.weight = (u16)(d[20] * 10); f.spacing = d[23] / 10.f;
            const float w = UI::Plate::TextWidth(o.s, f), x = d[2] & 0x10 ? X(4) : d[2] & 0x20 ? X(4) + L(8) - w : X(4) + (L(8) - w) / 2.f;
            o.b = { x, L(6) - o.size, x + w, L(6) };
        }
        else if (d[0] != OpFillRect && d[0] != OpImage && d[0] != OpGradient) continue;
        out.push_back(o);
    }
    return out;
}
// Without the background, whose last piece is the leaves at the top (MenuParts::Backdrop).
template <typename T> static std::vector<T> InFront(const std::vector<T> &ops)
{
    size_t from = 0;
    for (size_t i = 0; i < ops.size(); i++) if (ops[i].s.find("f_back_top") != std::string::npos) from = i + 1;
    return std::vector<T>(ops.begin() + from, ops.end());
}
static bool Whole(const Box &b, float left, float right) { return b.x0 <= left + 1.f && b.x1 >= right - 1.f && b.y0 <= 1.f && b.y1 >= 1079.f; }

static void Widths(const std::string &name, const std::function<void(void)> &draw)
{
    UI::Design::SetPictureAspect(16.f / 9.f);
    draw();
    const std::vector<WidthOp> ops = WidthOps();
    // By name: how far each slice reaches; the texts one by one.
    struct Span { float x0 = 1e9f, x1 = -1e9f; };
    const auto spans = [](const std::vector<WidthOp> &of) {
        std::map<std::string, Span> out;
        for (const WidthOp &o : of)
            if (o.op == UI::Record::OpSlice || o.op == UI::Record::OpAsset) { Span &s = out[o.s]; s.x0 = std::min(s.x0, o.b.x0); s.x1 = std::max(s.x1, o.b.x1); }
        return out;
    };
    const auto wholes = [](const std::vector<WidthOp> &of, float l, float r) { int n = 0; for (const WidthOp &o : of) n += Whole(o.b, l, r); return n; };
    const auto texts = [](const std::vector<WidthOp> &of) { std::vector<const WidthOp *> out; for (const WidthOp &o : of) if (o.op == UI::Record::OpText2) out.push_back(&o); return out; };
    const std::map<std::string, Span> was = spans(ops);
    const int covers = wholes(ops, 0.f, 1920.f);
    for (float aspect : PictureShapes)
    {
        UI::Design::SetPictureAspect(aspect);
        const float left = 960.f - 540.f * aspect, right = 1920.f - left, k = std::min(1.f, (960.f - left) / 960.f);
        draw();
        const std::vector<WidthOp> now = WidthOps();
        const auto bad = [&](const std::string &what) { CHECK(!"picture width"); std::printf("  %s, %.2f wide: %s\n", name.c_str(), aspect, what.c_str()); };
        if (wholes(now, left, right) != covers) bad("the background or a veil doesn't cover the picture");
        const std::map<std::string, Span> is = spans(now);
        if (is.size() != was.size()) bad("other slices");
        for (const auto &s : was)
        {
            const auto it = is.find(s.first);
            if (it == is.end()) { bad(s.first + " is missing"); continue; }
            // (Honeycomb's corner flower sits on a panel that floats: it stays with it.)
            if (s.first != "hc_f_corner" && s.second.x1 >= 1919.f && it->second.x1 < right - 1.f) bad(s.first + " stops short of the right side");
            if (s.second.x0 <= 1.f && it->second.x0 > left + 1.f) bad(s.first + " stops short of the left side");
            if (s.second.x1 < 1919.f && it->second.x1 > right + 1.f) bad(s.first + " is cut at the right side");
            if (s.second.x0 > 1.f && it->second.x0 < left - 1.f) bad(s.first + " is cut at the left side");
        }
        const std::vector<const WidthOp *> a = texts(ops), b = texts(now);
        if (a.size() != b.size()) { bad("other texts"); continue; }
        for (size_t i = 0; i < a.size(); i++)
        {
            if (a[i]->s != b[i]->s || std::fabs(a[i]->size * k - b[i]->size) > 0.7f) bad("another text: " + b[i]->s);
            if (a[i]->b.x0 >= 0.f && a[i]->b.x1 <= 1920.f && (b[i]->b.x0 < left + 20.f || b[i]->b.x1 > right - 20.f)) bad("text cut: " + b[i]->s);
        }
        s_widths++;
    }
    UI::Design::SetPictureAspect(16.f / 9.f);
}
