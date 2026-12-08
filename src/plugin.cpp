#include "geometry.hpp"

#include <hyprland/src/plugins/PluginAPI.hpp>
#include <hyprland/src/config/values/types/IntValue.hpp>
#include <hyprland/src/desktop/state/FocusState.hpp>
#include <hyprland/src/layout/algorithm/TiledAlgorithm.hpp>
#include <hyprland/src/managers/fullscreen/handler/FullscreenHandler.hpp>
#include <hyprland/src/state/MonitorState.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <unordered_map>

namespace {
using namespace Layout;
using ultrawide::Edge;
using ultrawide::Id;
using ultrawide::Rect;
using Config::Values::CIntValue;

SP<CIntValue> maxColumns, minWidth, minHeight;

Id idOf(const SP<ITarget>& t) { return reinterpret_cast<Id>(t.get()); }

Rect rectOf(const CBox& box) { return {box.x, box.y, box.w, box.h}; }

std::size_t columnLimit() {
    return static_cast<std::size_t>(std::max<Config::INTEGER>(1, maxColumns->value()));
}

ultrawide::Minimum minimum() {
    return {static_cast<double>(minWidth->value()), static_cast<double>(minHeight->value())};
}

Edge resizeEdge(bool automatic, bool leading, bool trailing) {
    if (automatic)
        return Edge::automatic;
    if (leading)
        return Edge::leading;
    return trailing ? Edge::trailing : Edge::none;
}

// The native factory creates one algorithm and one grid per layout space.
class Ultrawide final : public ITiledAlgorithm {
  public:
    void newTarget(SP<ITarget> t) override { insert(t, {}); }

    void movedTarget(SP<ITarget> t, std::optional<Vector2D> point) override {
        if (!t)
            return;
        const auto& drag = g_layoutManager->dragController();
        if (drag->wasDraggingWindow() && drag->mode() == MBIND_MOVE) {
            if (dragOrigin_ && dragOrigin_->target.lock() == t && dragOrigin_->limit == columnLimit())
                grid_ = std::move(dragOrigin_->grid);
            if (!point)
                point = g_pInputManager->getMouseCoordsInternal();
        }
        insert(t, point);
    }

    void removeTarget(SP<ITarget> t) override {
        if (!t || !targets_.erase(idOf(t)))
            return;
        // A native move temporarily floats the tile. On a drop back into
        // this space we can swap just two slots, preserving all row splits.
        // Any intervening membership change or manual edit cancels the copy.
        dragOrigin_.reset();
        const auto& drag = g_layoutManager->dragController();
        if (drag->mode() == MBIND_MOVE && drag->target() == t)
            dragOrigin_ = DragOrigin{t, grid_, columnLimit()};
        grid_.remove(idOf(t));
        if (const auto w = t->window(); w && Fullscreen::controller()->isFullscreen(w))
            Fullscreen::controller()->setFullscreenMode(w, Fullscreen::FSMODE_NONE);
        apply();
    }

    void swapTargets(SP<ITarget> a, SP<ITarget> b) override {
        if (!a || !b || a == b)
            return;
        dragOrigin_.reset();
        const auto first = idOf(a), second = idOf(b);
        const bool hasFirst = targets_.contains(first), hasSecond = targets_.contains(second);
        grid_.swap(first, second);
        if (hasFirst != hasSecond) {
            targets_.erase(hasFirst ? first : second);
            targets_[hasFirst ? second : first] = hasFirst ? b : a;
        }
        // ITarget::swap completes both space assignments before recalculating.
    }

    void recalculate(eRecalculateReason) override { apply(); }

    void resizeTarget(const Vector2D& delta, SP<ITarget> t, eRectCorner corner) override {
        const auto space = liveSpace();
        if (!space || !t)
            return;
        const auto x = resizeEdge(corner == CORNER_NONE, edgeLeft(corner), edgeRight(corner));
        const auto y = resizeEdge(corner == CORNER_NONE, edgeTop(corner), edgeBottom(corner));
        if (grid_.resize(idOf(t), rectOf(space->workArea()), minimum(), x, y, delta.x, delta.y)) {
            dragOrigin_.reset();
            apply(g_layoutManager->dragController()->target() == t);
        }
    }

    SP<ITarget> getNextCandidate(SP<ITarget> old) override {
        if (!old)
            return nullptr;
        const auto center = old->position().middle();
        double distance = std::numeric_limits<double>::infinity();
        SP<ITarget> best;
        for (const auto& [id, weak] : targets_) {
            const auto t = weak.lock();
            if (!t || t == old)
                continue;
            const auto d = t->position().middle().distanceSq(center);
            if (d < distance || (d == distance && best && id < idOf(best))) {
                distance = d;
                best = t;
            }
        }
        return best;
    }

    void moveTargetInDirection(SP<ITarget> t, Math::eDirection dir, bool silent) override {
        const auto space = liveSpace();
        if (!space || !t || !targets_.contains(idOf(t)))
            return;
        using ultrawide::Direction;
        Direction direction;
        switch (dir) {
            case Math::DIRECTION_LEFT:  direction = Direction::left; break;
            case Math::DIRECTION_RIGHT: direction = Direction::right; break;
            case Math::DIRECTION_UP:    direction = Direction::up; break;
            case Math::DIRECTION_DOWN:  direction = Direction::down; break;
            default: return;
        }
        if (const auto id = grid_.neighbour(idOf(t), direction, rectOf(space->workArea()), minimum())) {
            const auto other = targets_.at(*id).lock();
            if (!other)
                return;
            t->swap(other);
            if (silent && other->window())
                Desktop::focusState()->fullWindowFocus(other->window(), Desktop::FOCUS_REASON_KEYBIND);
            return;
        }
        static const CConfigValue<Config::INTEGER> fallback("binds:window_direction_monitor_fallback");
        if (!*fallback)
            return;
        const auto monitor = State::monitorState()->query().relativeTo(space->workspace()->m_monitor.lock()).inDirection(dir).run();
        if (monitor && monitor != space->workspace()->m_monitor && monitor->m_activeWorkspace)
            t->assignToSpace(monitor->m_activeWorkspace->space(), focalPointForDir(t, dir));
    }

    Config::ErrorResult layoutMsg(const std::string_view& msg) override {
        if (msg != "equalize" && msg != "reset")
            return Config::configError("ultrawide accepts equalize or reset");
        dragOrigin_.reset();
        grid_.equalize();
        apply();
        return {};
    }

  private:
    SP<CSpace> liveSpace() const {
        auto space = m_parent ? m_parent->space() : nullptr;
        if (!space || !space->workspace() || !space->workspace()->m_monitor)
            return nullptr;
        return space;
    }

    SP<ITarget> tileAt(const SP<CSpace>& space, Vector2D p) const {
        for (const auto& [id, box] : grid_.tiles(rectOf(space->workArea()), minimum())) {
            if (p.x >= box.x && p.x < box.x + box.width && p.y >= box.y && p.y < box.y + box.height)
                return targets_.at(id).lock();
        }
        return nullptr;
    }

    void insert(const SP<ITarget>& t, std::optional<Vector2D> point) {
        dragOrigin_.reset();
        if (!t)
            return;
        grid_.setMaxColumns(columnLimit());
        const auto id = idOf(t);
        if (auto it = targets_.find(id); it != targets_.end() && it->second.expired())
            grid_.remove(id);
        targets_[id] = t;
        grid_.add(id);
        if (const auto space = liveSpace(); point && space) {
            if (const auto other = tileAt(space, *point); other && other != t)
                grid_.swap(id, idOf(other));
        }
        apply();
    }

    void apply(bool interactive = false) {
        // Applying a native box can synchronously unmap/remove a target.
        // Restart with the latest grid before delivering any stale rectangles.
        if (applying_) {
            pending_ = true;
            return;
        }
        applying_ = true;
        do {
            pending_ = false;
            applyOnce(interactive);
        } while (pending_);
        applying_ = false;
    }

    void applyOnce(bool interactive) {
        if (dragOrigin_ && (dragOrigin_->limit != columnLimit() || g_layoutManager->dragController()->mode() != MBIND_MOVE))
            dragOrigin_.reset();
        std::erase_if(targets_, [this](const auto& entry) {
            if (!entry.second.expired())
                return false;
            dragOrigin_.reset();
            grid_.remove(entry.first);
            return true;
        });
        grid_.setMaxColumns(columnLimit());
        const auto space = liveSpace();
        if (!space)
            return;
        if (Fullscreen::controller()->hasFullscreen(space->workspace(), true)) {
            m_defaultFullscreenHandler->syncTargetSizeAndPosition();
            return;
        }
        for (const auto& [id, r] : grid_.tiles(rectOf(space->workArea()), minimum())) {
            const auto target = targets_.at(id).lock();
            if (!target || target->space() != space)
                continue;
            // Round shared endpoints together, including on negative-origin monitors.
            const double x = std::round(r.x), y = std::round(r.y);
            const CBox box{x, y, std::round(r.x + r.width) - x, std::round(r.y + r.height) - y};
            if (interactive && box == target->position())
                continue;
            target->setPositionGlobal(box);
            if (pending_)
                break;
            if (interactive)
                target->warpPositionSize();
            if (pending_)
                break;
        }
    }

    ultrawide::Grid grid_;
    std::unordered_map<Id, WP<ITarget>> targets_;
    struct DragOrigin {
        WP<ITarget> target;
        ultrawide::Grid grid;
        std::size_t limit;
    };
    std::optional<DragOrigin> dragOrigin_;
    bool applying_ = false, pending_ = false;
};

SP<CIntValue> setting(HANDLE handle, const char* name, const char* description, Config::INTEGER value) {
    Config::Values::SIntValueOptions options;
    options.min = 1;
    options.refresh = Config::Supplementary::REFRESH_LAYOUTS;
    auto setting = makeShared<CIntValue>(name, description, value, std::move(options));
    if (!HyprlandAPI::addConfigValueV2(handle, setting))
        throw std::runtime_error(std::string("could not register ") + name);
    return setting;
}
} // namespace

APICALL EXPORT std::string PLUGIN_API_VERSION() { return HYPRLAND_API_VERSION; }

APICALL EXPORT PLUGIN_DESCRIPTION_INFO PLUGIN_INIT(HANDLE handle) {
    if (std::string_view(__hyprland_api_get_hash()) != __hyprland_api_get_client_hash())
        throw std::runtime_error("hypr-ultrawide ABI mismatch: rebuild against this Hyprland");
    maxColumns = setting(handle, "plugin:ultrawide:max_columns", "Maximum tiled columns", 4);
    minWidth = setting(handle, "plugin:ultrawide:min_column_width", "Minimum column allocation in logical pixels", 320);
    minHeight = setting(handle, "plugin:ultrawide:min_row_height", "Minimum row allocation in logical pixels", 180);
    if (!HyprlandAPI::addTiledAlgo(handle, "ultrawide", &typeid(Ultrawide), [] { return makeUnique<Ultrawide>(); }))
        throw std::runtime_error("could not register the ultrawide layout");
    return {"hypr-ultrawide", "Balanced columns for ultrawide monitors", "Dankomaister", "0.1.1"};
}

// Hyprland unregisters the factory, replaces live algorithms and removes
// plugin-owned settings before unloading this shared object.
