// 0.8.0 radial action wheel (api.h FlorinidaRadial). Centred, diameter 64% of the shorter side; eight
// equal annular slots from 12 o'clock clockwise with parallel gaps; a navy hub with the context, the
// selected title and the target; flat two-tone icons (radial-icons.inc) above upright labels fitted inside each slot.
// Geometry is in units of R (outer radius) so every resolution draws the same wheel.
#include "radial-icons.inc"
namespace radial {
constexpr float kDiameter = .64f, kRingInner = .49f, kHub = .43f, kPi = 3.14159265358979f, kStep = kPi / 4;
// Navy, worn white and gold of the Key Lento seal, the same palette the icons use.
const ImU32 kSlot = IM_COL32(16,29,54,214), kSlotOff = IM_COL32(26,30,38,130), kSelected = IM_COL32(46,92,162,238),
    kSelectedOff = IM_COL32(64,72,86,215), kEdge = IM_COL32(255,255,255,30), kGold = IM_COL32(224,169,46,255),
    kHubFill = IM_COL32(10,20,40,242), kHubEdge = IM_COL32(224,169,46,128), kInk = IM_COL32(244,242,236,255),
    kInkOff = IM_COL32(140,148,160,150), kMuted = IM_COL32(179,188,203,255), kFooterInk = IM_COL32(220,226,234,235),
    kFooterBack = IM_COL32(12,18,28,170);

// Our angle a: 0 up, clockwise. ImGui's: 0 right, clockwise on screen (y down).
inline float Im(float a) { return a - kPi * .5f; }

// One flat icon in a box of half-size s centred on c. A disabled one is mixed towards the slot instead of
// made transparent, so the shapes that lie on top of each other never show through.
void Icon(ImDrawList* dl, std::uint32_t icon, ImVec2 c, float s, bool enabled) {
    if (icon >= FlorinidaIconCount) return;
    auto muted = [](ImU32 col) {
        const int slot[3] = {44, 50, 61};
        int out[3];
        for (int i = 0; i < 3; ++i) out[i] = (static_cast<int>((col >> (i * 8)) & 0xFF) * 38 + slot[i] * 62) / 100;
        return IM_COL32(out[0], out[1], out[2], 255);
    };
    const float unit = s / 5000.f;  // table values are hundredths of a 100-wide box
    const IconRange range = kIconRanges[icon];
    for (int i = range.first; i < range.first + range.count; ++i) {
        const IconShape& shape = kIconShapes[i];
        const ImU32 col = enabled ? kIconPalette[shape.color] : muted(kIconPalette[shape.color]);
        for (int k = shape.first; k < shape.first + shape.count; ++k)
            dl->PathLineTo(ImVec2(c.x + (kIconPoints[k][0] - 5000) * unit, c.y + (kIconPoints[k][1] - 5000) * unit));
        if (shape.width) dl->PathStroke(col, (std::max)(1.f, shape.width * unit), ImDrawFlags_Closed);
        else dl->PathFillConcave(col);
    }
}

// Greedy word wrap into at most two lines no wider than maxW, shrinking the size down to minSize.
// shortcut: at the minimum an over-long label keeps two lines and may overflow; labels are short today.
struct Fit { float size = 0; int lines = 0; const char* b[2]{}; const char* e[2]{}; };
Fit Wrap(ImFont* font, const std::string& text, float size, float minSize, float maxW) {
    const char* const begin = text.data();
    const char* const end = begin + text.size();
    for (;; size = (std::max)(minSize, size * .92f)) {
        Fit fit;
        fit.size = size;
        const char* line = begin;
        bool ok = true;
        while (ok) {
            while (line < end && *line == ' ') ++line;
            if (line >= end) break;
            if (fit.lines == 2) { ok = false; break; }
            const char* cut = line;  // end of the longest whole-word prefix that fits
            for (const char* p = line; p <= end; ++p) {
                if (p != end && *p != ' ') continue;
                if (font->CalcTextSizeA(size, FLT_MAX, 0, line, p).x > maxW) break;
                cut = p;
                if (p == end) break;
            }
            if (cut == line) {       // a single word wider than the slot
                while (cut < end && *cut != ' ') ++cut;
                ok = false;
            }
            fit.b[fit.lines] = line; fit.e[fit.lines] = cut; ++fit.lines;
            line = cut;
        }
        if (ok || size <= minSize) {
            if (!ok) {               // the rest goes on the last line
                while (line < end && *line == ' ') ++line;
                if (fit.lines < 2 && line < end) { fit.b[fit.lines] = line; fit.e[fit.lines] = end; ++fit.lines; }
                else if (fit.lines == 2) fit.e[1] = end;
            }
            return fit;
        }
    }
}

void Centred(ImDrawList* dl, ImFont* font, float size, ImVec2 c, ImU32 col, const char* b, const char* e) {
    const ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0, b, e);
    dl->AddText(font, size, ImVec2(std::round(c.x - ts.x * .5f), std::round(c.y - size * .5f)), col, b, e);
}
}  // namespace radial

void DrawRadial(Chain& c, ImDrawList* dl, const draw::Radial& w, float W, float H) {
    using namespace radial;
    const float m = (std::min)(W, H);
    if (!(m > 0)) return;
    ImFont* regular = c.fonts[draw::kFontRegular] ? c.fonts[draw::kFontRegular] : ImGui::GetFont();
    ImFont* bold = c.fonts[draw::kFontBold] ? c.fonts[draw::kFontBold] : regular;
    ImFont* display = c.fonts[draw::kFontDisplay] ? c.fonts[draw::kFontDisplay] : bold;
    const float R = m * kDiameter * .5f, rIn = R * kRingInner, hub = R * kHub;
    const ImVec2 o(W * .5f, H * .5f);
    const float gap = (std::max)(3.f, R * .022f);
    const int segs = (std::max)(12, static_cast<int>(R / 6));
    auto at = [&](float a, float r) { return ImVec2(o.x + std::sin(a) * r, o.y - std::cos(a) * r); };
    // Parallel-sided gaps: the angular inset at radius r is asin(gap/2 / r).
    auto inset = [&](float r) { return std::asin((std::min)(1.f, gap * .5f / r)); };
    auto slotPath = [&](int i) {
        const float a = i * kStep, h = kStep * .5f, d1 = inset(R), d0 = inset(rIn);
        dl->PathArcTo(o, R, Im(a - h + d1), Im(a + h - d1), segs);
        dl->PathArcTo(o, rIn, Im(a + h - d0), Im(a - h + d0), segs);
    };
    for (int i = 0; i < draw::Radial::kSlots; ++i) {
        const bool on = w.slots[i].enabled, chosen = i == w.selected;
        slotPath(i);
        dl->PathFillConcave(chosen ? (on ? kSelected : kSelectedOff) : (on ? kSlot : kSlotOff));
        slotPath(i);
        dl->PathStroke(kEdge, 1.f, ImDrawFlags_Closed);
    }
    if (w.selected >= 0) {
        // Thin gold arc along the selected slot's outer edge, inside it.
        const float a = w.selected * kStep, h = kStep * .5f, d1 = inset(R), arcW = (std::max)(2.f, R * .028f);
        dl->PathArcTo(o, R - arcW * .5f, Im(a - h + d1), Im(a + h - d1), segs);
        dl->PathStroke(kGold, arcW);
    }
    dl->AddCircleFilled(o, hub, kHubFill, segs * 2);
    dl->AddCircle(o, hub, kHubEdge, segs * 2, (std::max)(1.f, R * .008f));
    if (w.selected >= 0) {
        // Small white pointer from the hub rim toward the selected slot.
        const float a = w.selected * kStep, tip = R * .48f, base = R * .42f, half = R * .05f;
        const ImVec2 b = at(a, base), side(std::cos(a) * half, std::sin(a) * half);
        dl->AddTriangleFilled(at(a, tip), ImVec2(b.x + side.x, b.y + side.y), ImVec2(b.x - side.x, b.y - side.y), kInk);
    }
    // Slot contents: glyph above an upright label, the block centred mid-ring and sized to stay inside the
    // slot at any of the eight angles (a 0.40R x 0.38R block at 0.745R; the drawings leave their box corners empty).
    const float s = R * .12f, gapI = R * .005f, maxW = R * .36f;
    for (int i = 0; i < draw::Radial::kSlots; ++i) {
        const auto& slot = w.slots[i];
        const ImU32 ink = slot.enabled ? kInk : kInkOff;
        const ImVec2 mid = at(i * kStep, (rIn + R) * .5f);
        Fit fit = Wrap(bold, slot.label, R * .064f, R * .05f, maxW);
        // Arabic arrives in screen order (letters U+FE70 to U+FEFF, so EF B9 to EF BB): its first words end the text.
        bool arabic = false;
        for (size_t k = 0; k + 1 < slot.label.size(); ++k)
            arabic |= slot.label[k] == '\xEF' && slot.label[k + 1] >= '\xB9' && slot.label[k + 1] <= '\xBB';
        if (arabic && fit.lines == 2) { std::swap(fit.b[0], fit.b[1]); std::swap(fit.e[0], fit.e[1]); }
        const float lineH = fit.size * 1.05f;
        const bool glyph = slot.icon != FlorinidaIconNone && slot.icon < FlorinidaIconCount;
        const float blockH = (glyph ? 2 * s + gapI : 0) + fit.lines * lineH;
        float y = mid.y - blockH * .5f;
        if (glyph) { Icon(dl, slot.icon, ImVec2(mid.x, y + s), s, slot.enabled); y += 2 * s + gapI; }
        for (int k = 0; k < fit.lines; ++k, y += lineH)
            Centred(dl, bold, fit.size, ImVec2(mid.x, y + lineH * .5f), ink, fit.b[k], fit.e[k]);
    }
    // Hub: gold upper-case context, white title (the selected label if none is given), muted target.
    std::string context = w.context;
    for (char& ch : context) if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
    if (!context.empty())
        Centred(dl, display, R * .06f, ImVec2(o.x, o.y - hub * .42f), kGold, context.data(), context.data() + context.size());
    const std::string& title = !w.title.empty() || w.selected < 0 ? w.title : w.slots[w.selected].label;
    if (!title.empty()) {
        float size = R * .105f;
        const float room = hub * 1.7f;
        const float width = bold->CalcTextSizeA(size, FLT_MAX, 0, title.data(), title.data() + title.size()).x;
        if (width > room) size = (std::max)(R * .06f, size * room / width);
        Centred(dl, bold, size, ImVec2(o.x, o.y + hub * .02f), kInk, title.data(), title.data() + title.size());
    }
    if (!w.target.empty())
        Centred(dl, regular, R * .065f, ImVec2(o.x, o.y + hub * .30f), kMuted, w.target.data(), w.target.data() + w.target.size());
    // Compact footer below the wheel.
    const std::string footer = !w.footer.empty() ? w.footer
        : w.controller ? std::string("Release to select    B to cancel") : std::string("Release to select    Esc to cancel");
    const float fs = m * .022f;
    const ImVec2 fc(o.x, o.y + R + m * .045f);
    const ImVec2 ts = regular->CalcTextSizeA(fs, FLT_MAX, 0, footer.data(), footer.data() + footer.size());
    const float padX = fs * .9f, padY = fs * .35f;
    dl->AddRectFilled(ImVec2(fc.x - ts.x * .5f - padX, fc.y - fs * .5f - padY),
                      ImVec2(fc.x + ts.x * .5f + padX, fc.y + fs * .5f + padY), kFooterBack, fs);
    Centred(dl, regular, fs, fc, kFooterInk, footer.data(), footer.data() + footer.size());
}
