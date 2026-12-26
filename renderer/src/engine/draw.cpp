// GENERIC. See draw.h.
#include "draw.h"

#include <algorithm>
#include <atomic>

namespace shvi::draw {

DrawList::DrawList() : front_(std::make_shared<const Frame>()) {}

void DrawList::AddRect(float x, float y, float w, float h, std::uint32_t rgba) {
    Item it;
    it.kind = Item::Kind::Rect;
    it.x = x, it.y = y, it.w = w, it.h = h;
    it.rgba = rgba;
    back_.push_back(std::move(it));
}

void DrawList::AddArt(Item::Kind kind, float x, float y, float w, float h) {
    Item item;
    item.kind = kind;
    item.x = x; item.y = y; item.w = w; item.h = h;
    back_.push_back(std::move(item));
}
void DrawList::AddPortrait(std::uint64_t token,float x,float y,float w,float h,float cx,float cy,float cw,float ch) {
    Item item;
    item.kind=Item::Kind::Portrait;
    item.x=x; item.y=y; item.w=w; item.h=h; item.token=token;
    item.cropX=cx; item.cropY=cy; item.cropW=cw; item.cropH=ch;
    back_.push_back(std::move(item));
}

void DrawList::AddUnits(Units units) {
    Item item;
    item.kind = Item::Kind::Units;
    item.units = std::make_shared<const Units>(std::move(units));
    back_.push_back(std::move(item));
}

void DrawList::AddRadial(Radial wheel) {
    Item item;
    item.kind = Item::Kind::Radial;
    item.radial = std::make_shared<const Radial>(std::move(wheel));
    back_.push_back(std::move(item));
}

void DrawList::AddText(std::string_view text, float x, float y, float scale, std::uint32_t rgba, int align, int font) {
    Item it;
    it.kind = Item::Kind::Text;
    it.x = x, it.y = y;
    it.rgba = rgba;
    it.scale = scale;
    it.align = std::clamp(align, 0, 2);
    it.font = font >= 0 && font < kFontCount ? font : kFontRegular;
    it.text.assign(text);
    back_.push_back(std::move(it));
}

void DrawList::Swap(Frame next) {
    auto f = std::make_shared<const Frame>(std::move(next));
    std::shared_ptr<const Frame> old;
    {
        std::lock_guard<std::mutex> lock(mu_);
        old = std::move(front_);
        front_ = std::move(f);
        ++gen_;
    }
    // `old` is released here, outside the lock.
}

void DrawList::Publish() {
    Frame next;
    next.swap(back_);
    Swap(std::move(next));
}

void DrawList::Clear() {
    back_.clear();
    Swap(Frame{});
}

std::shared_ptr<const Frame> DrawList::Front() const {
    std::lock_guard<std::mutex> lock(mu_);
    return front_;
}

std::uint64_t DrawList::Generation() const {
    std::lock_guard<std::mutex> lock(mu_);
    return gen_;
}

DrawList& List() {
    static DrawList d;
    return d;
}

void FinishTick(bool pluginsRan) {
    if (pluginsRan) List().Publish();
    else List().Clear();
}

namespace {
std::atomic<Platform*> g_platform{nullptr};
}

void SetPlatform(Platform* p) { g_platform.store(p); }

void Rect(float x, float y, float w, float h, std::uint32_t rgba) { List().AddRect(x, y, w, h, rgba); }

void Text(const char* utf8, float x, float y, float scale, std::int32_t font, std::uint32_t rgba, std::int32_t align) {
    if (!utf8) return;
    List().AddText(std::string_view(utf8), x, y, scale, rgba, align, font);
}

void DisableMenuControls() {
    if (Platform* p = g_platform.load()) p->DisableMenuControls();
}

}  // namespace shvi::draw
