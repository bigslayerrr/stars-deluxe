// The picture that looks over a panel (Screens/MenuRest.hpp), for the test of each menu that has it: only after a
// minute without input, only where nothing is open, never on a text or a button, whatever the picture's shape.
static void RestChecks(void)
{
    const auto part = [](const Op &o, const char *name) { return o.kind == Op::Slice && Starts(o.s, name); };
    int seen = 0;
    for (float shape : { 4.f / 3.f, 1.6f, 16.f / 9.f, 2.f, 21.f / 9.f })
        for (PartyLook look : { PartyLook::Edge, PartyLook::Honeycomb })
            for (const Scene &s : Scenes(Langs[1]))
            {
                UI::Design::SetPictureAspect(shape);
                auto v = s.view;
                v.look = look;
                RestClock c;
                const std::vector<Op> plain = Draw(v, c);
                c.rest.idle = 59.9f;
                CHECK(Draw(v, c).size() == plain.size());
                c.rest.idle = 61.f;
                const std::vector<Op> with = Draw(v, c);
                int heads = 0, lows = 0;
                Box pic = {};
                for (const Op &o : with)
                    if (part(o, "rest_a")) { heads++; pic = o.b; } else if (part(o, "rest_b")) { lows++; pic.y1 = o.b.y1; }
                CHECK(heads <= 1 && lows == heads && with.size() == plain.size() + 2 * heads);
                if (heads == 0) continue;
                seen++;
                CHECK(pic.y0 >= 0.f && pic.x0 >= 0.f && pic.x1 <= 1920.f);
                for (const Op &o : with)
                    if (o.kind == Op::Text || part(o, "button_") || part(o, "f_bloom") || part(o, "hc_f_bloom"))
                        if (Meet(pic, o.b)) { std::printf("  picture on %s, %s, %.2f\n", o.s.c_str(), s.name.c_str(), shape); CHECK(false); }
                const auto head = [&](RestClock k) { for (const Op &o : Draw(v, k)) if (part(o, "rest_a")) return o; return Op(); };
                RestClock k;
                k.rest.idle = 60.1f;
                const Op rising = head(k);
                CHECK(rising.b.y1 - rising.b.y0 < pic.y1 - pic.y0 && std::fabs(rising.b.y1 - head(c).b.y1) < 1.6f);    // comes up behind the edge
                k.rest.idle = 62.05f;
                CHECK(head(k).s == "rest_a_blink");
                k.still = true;
                CHECK(head(k).s == "rest_a");             // Reduced / Off: it is just there
                k.rest = MenuRest(); k.rest.gone = 0.05f; k.rest.had = 1.f;
                CHECK(head(k).s.empty());
                k.still = false;
                CHECK(!head(k).s.empty());                  // ducks
                k.rest.gone = 0.2f;
                CHECK(head(k).s.empty());
            }
    CHECK(seen > 0);
    // Drawn while it moves or blinks, and not in between.
    MenuRest m;
    m.idle = 60.2f; CHECK(RestMoving(m, false) && RestMoving(m, true));
    m.idle = 61.f;  CHECK(!RestMoving(m, false) && !RestMoving(m, true));
    m.idle = 67.1f; CHECK(RestMoving(m, false) && !RestMoving(m, true));
    m.idle = 3.f;   CHECK(!RestMoving(m, false));
    m.gone = 0.1f; m.had = 1.f; CHECK(RestMoving(m, false) && RestMoving(m, true));
    UI::Design::SetPictureAspect(16.f / 9.f);
    std::printf("  the rest picture: in %d pictures\n", seen);
}
