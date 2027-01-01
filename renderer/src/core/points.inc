// Icons over places in the world (api.h FlorinidaPoints): a navy disc with a blue ring, a white glyph and a small pointer.
void DrawPoint(ImDrawList* dl, const FlorinidaPoint& p, float W, float H) {
    const int first = dl->VtxBuffer.Size;
    const float r = p.size * H * .5f, g = r * .56f;
    const ImVec2 c(p.x * W, p.y * H);
    const ImU32 navy = IM_COL32(16,29,54,255), blue = p.icon == FlorinidaPointAlert ? IM_COL32(255,78,56,255) : IM_COL32(77,163,255,255), white = IM_COL32(244,242,236,255);
    auto at = [&](float u, float v) { return ImVec2(c.x + u * g, c.y + v * g); };
    dl->AddTriangleFilled({c.x + r * .34f, c.y + r * .9f}, {c.x, c.y + r * 1.4f}, {c.x - r * .34f, c.y + r * .9f}, blue);
    dl->AddCircleFilled(c, r, blue, 40);
    dl->AddCircleFilled(c, r * .9f, navy, 40);
    switch (p.icon) {
        case FlorinidaPointClock:
            dl->AddCircle(c, g * .92f, white, 32, g * .2f);
            dl->AddLine(at(0,.06f), at(0,-.58f), white, g * .2f);
            dl->AddLine(at(-.06f,0), at(.46f,.0f), white, g * .2f);
            break;
        case FlorinidaPointPistol: {
            const ImVec2 body[]{at(-1,-.6f), at(1,-.6f), at(1,-.12f), at(.92f,.8f), at(.4f,.8f), at(.3f,-.08f), at(-1,-.08f)};
            dl->AddConcavePolyFilled(body, 7, white);
            const ImVec2 guard[]{at(-.22f,-.08f), at(-.12f,.32f), at(.34f,.32f)};
            dl->AddPolyline(guard, 3, white, 0, g * .14f);
            break;
        }
        case FlorinidaPointShirt: {
            const ImVec2 shirt[]{at(-.34f,-.8f), at(0,-.48f), at(.34f,-.8f), at(.66f,-.68f), at(1.05f,-.16f), at(.72f,.12f), at(.52f,-.1f),
                                 at(.52f,.84f), at(-.52f,.84f), at(-.52f,-.1f), at(-.72f,.12f), at(-1.05f,-.16f), at(-.66f,-.68f)};
            dl->AddConcavePolyFilled(shirt, 13, white);
            break;
        }
        case FlorinidaPointCar:
            radial::Icon(dl, FlorinidaIconPatrolCar, c, r * .72f, true);
            break;
        case FlorinidaPointAlert:  // red ring, exclamation mark
            dl->AddRectFilled(at(-.17f,-.95f), at(.17f,.3f), white, g * .1f);
            dl->AddCircleFilled(at(0,.74f), g * .21f, white, 16);
            break;
        case FlorinidaPointEvidence:
            radial::Icon(dl, FlorinidaIconEvidence, c, r * .64f, true);
            break;
        case FlorinidaPointWrench: {
            dl->AddLine(at(-.68f,.68f), at(.3f,-.3f), white, g * .42f);
            dl->AddCircleFilled(at(-.68f,.68f), g * .21f, white, 16);
            dl->AddCircleFilled(at(.42f,-.42f), g * .52f, white, 24);
            const ImVec2 jaw[]{at(.28f,-.56f), at(.98f,-1.26f), at(1.26f,-.98f), at(.56f,-.28f)};
            dl->AddConvexPolyFilled(jaw, 4, navy);
            break;
        }
    }
    const float alpha = (std::min)(1.f, p.alpha);
    for (int i = first; i < dl->VtxBuffer.Size; ++i) {
        auto& col = dl->VtxBuffer[i].col;
        col = (col & ~IM_COL32_A_MASK) | (static_cast<ImU32>(((col >> IM_COL32_A_SHIFT) & 0xFF) * alpha) << IM_COL32_A_SHIFT);
    }
}

void DrawPoints(ImDrawList* dl, float W, float H) {
    AcquireSRWLockShared(&screenLock);
    const PointFrame points = pointFrame;
    ReleaseSRWLockShared(&screenLock);
    if (GetTickCount64() - points.timestamp >= 150) return;
    for (int i = 0; i < points.count; ++i) DrawPoint(dl, points.at[i], W, H);
}
