#include "geometry.hpp"

#include <algorithm>
#include <cmath>

namespace ultrawide {
namespace {

std::vector<double> equalCuts(std::size_t count) {
    std::vector<double> cuts;
    for (std::size_t i = 1; i < count; ++i)
        cuts.push_back(static_cast<double>(i) / static_cast<double>(count));
    return cuts;
}

double minimumFraction(double pixels, double extent, std::size_t count) {
    return std::min(std::max(1.0, pixels) / extent, 1.0 / static_cast<double>(count));
}

// Clamp only the displayed boundaries. A temporarily smaller monitor must
// not erase the user's preferred proportions when the original area returns.
std::vector<double> boundaries(const std::vector<double>& cuts, double floor) {
    std::vector<double> result;
    result.reserve(cuts.size() + 2);
    result.push_back(0);
    for (std::size_t i = 0; i < cuts.size(); ++i) {
        const double upper = 1 - floor * static_cast<double>(cuts.size() - i);
        const double lower = std::min(upper, result.back() + floor);
        result.push_back(std::clamp(cuts[i], lower, upper));
    }
    result.push_back(1);
    return result;
}

bool moveBoundary(std::vector<double>& cuts, std::size_t slot, Edge edge,
                  double delta, double extent, double minimum) {
    if (cuts.empty() || delta == 0 || !std::isfinite(delta) || extent <= 0 || edge == Edge::none)
        return false;
    if (edge == Edge::automatic) {
        edge = slot == cuts.size() ? Edge::leading : Edge::trailing;
        if (edge == Edge::leading)
            delta = -delta;
    }
    const std::size_t boundary = slot + (edge == Edge::trailing ? 1 : 0);
    if (boundary == 0 || boundary > cuts.size())
        return false;

    const double floor = minimumFraction(minimum, extent, cuts.size() + 1);
    const auto displayed = boundaries(cuts, floor);
    const double lower = displayed[boundary - 1] + floor;
    const double upper = displayed[boundary + 1] - floor;
    if (lower > upper)
        return false;
    const double next = std::clamp(displayed[boundary] + delta / extent, lower, upper);
    if (std::abs(next - displayed[boundary]) < 1e-14)
        return false;

    cuts[boundary - 1] = next;
    // A successor held at its minimum can follow the edited cut. Pin it
    // to its old visible position in that case. Preserve the latent settings
    // of all other dividers for the return to a larger monitor.
    double previous = next;
    for (std::size_t i = boundary; i < cuts.size(); ++i) {
        const double ceiling = 1 - floor * static_cast<double>(cuts.size() - i);
        const double projected = std::clamp(cuts[i], std::min(ceiling, previous + floor), ceiling);
        if (cuts[i] <= cuts[i - 1] || std::abs(projected - displayed[i + 1]) > 1e-14)
            cuts[i] = displayed[i + 1];
        previous = displayed[i + 1];
    }
    return true;
}

} // namespace

std::optional<Grid::Slot> Grid::locate(Id id) const {
    for (std::size_t col = 0; col < columns_.size(); ++col) {
        const auto& rows = columns_[col].rows;
        const auto it = std::ranges::find(rows, id);
        if (it != rows.end())
            return Slot{col, static_cast<std::size_t>(it - rows.begin())};
    }
    return {};
}

void Grid::setMaxColumns(std::size_t count) {
    maxColumns_ = std::max<std::size_t>(1, count);
    if (columns_.size() != std::min(maxColumns_, size_))
        rebalance();
}

void Grid::add(Id id) {
    if (locate(id))
        return;
    if (columns_.size() < maxColumns_) {
        columns_.push_back({{id}, {}});
        cuts_ = equalCuts(columns_.size());
    } else {
        const auto col = columns_.size() - 1 - size_ % columns_.size();
        auto& column = columns_[col];
        column.rows.push_back(id);
        column.cuts = equalCuts(column.rows.size());
    }
    ++size_;
}

void Grid::remove(Id id) {
    const auto slot = locate(id);
    if (!slot)
        return;
    auto& column = columns_[slot->col];
    column.rows.erase(column.rows.begin() + static_cast<std::ptrdiff_t>(slot->row));
    --size_;
    if (size_ < columns_.size()) {
        // Every column held one target. Close this column in place.
        columns_.erase(columns_.begin() + static_cast<std::ptrdiff_t>(slot->col));
        cuts_ = equalCuts(columns_.size());
        return;
    }
    column.cuts = equalCuts(column.rows.size());
    rebalance();
}

void Grid::rebalance() {
    const auto count = std::min(size_, maxColumns_);
    if (!count)
        return;
    const auto wanted = [this, count](std::size_t i) -> std::size_t {
        if (i >= count)
            return 0;
        return size_ / count + (i >= count - size_ % count ? 1U : 0U);
    };

    // Retain every resident that fits. Only bottom rows from surplus columns
    // have to move. Fill deficits in their former left-to-right, top-down order.
    std::vector<Id> spare;
    for (std::size_t i = 0; i < columns_.size(); ++i) {
        auto& column = columns_[i];
        const auto keep = wanted(i);
        if (column.rows.size() <= keep)
            continue;
        spare.insert(spare.end(), column.rows.begin() + static_cast<std::ptrdiff_t>(keep), column.rows.end());
        column.rows.resize(keep);
        column.cuts = equalCuts(keep);
    }
    if (columns_.size() != count) {
        columns_.resize(count);
        cuts_ = equalCuts(count);
    }
    auto next = spare.begin();
    for (std::size_t i = 0; i < count; ++i) {
        auto& column = columns_[i];
        const auto missing = wanted(i) - column.rows.size();
        if (missing == 0)
            continue;
        const auto end = next + static_cast<std::ptrdiff_t>(missing);
        column.rows.insert(column.rows.end(), next, end);
        next = end;
        column.cuts = equalCuts(column.rows.size());
    }
}

void Grid::swap(Id first, Id second) {
    const auto a = locate(first);
    const auto b = locate(second);
    if (a)
        columns_[a->col].rows[a->row] = second;
    if (b)
        columns_[b->col].rows[b->row] = first;
}

void Grid::equalize() {
    cuts_ = equalCuts(columns_.size());
    for (auto& col : columns_)
        col.cuts = equalCuts(col.rows.size());
}

bool Grid::resize(Id id, Rect area, Minimum min, Edge horizontal, Edge vertical, double dx, double dy) {
    const auto slot = locate(id);
    if (!slot)
        return false;
    const bool x = moveBoundary(cuts_, slot->col, horizontal, dx, area.width, min.width);
    const bool y = moveBoundary(columns_[slot->col].cuts, slot->row, vertical, dy, area.height, min.height);
    return x || y;
}

std::optional<Id> Grid::neighbour(Id id, Direction direction, Rect area, Minimum min) const {
    const auto slot = locate(id);
    if (!slot || area.width <= 0 || area.height <= 0)
        return {};
    const auto& column = columns_[slot->col];
    switch (direction) {
        case Direction::up:
            if (slot->row == 0)
                return {};
            return column.rows[slot->row - 1];
        case Direction::down:
            if (slot->row + 1 == column.rows.size())
                return {};
            return column.rows[slot->row + 1];
        case Direction::left:
            if (slot->col == 0)
                return {};
            break;
        case Direction::right:
            if (slot->col + 1 == columns_.size())
                return {};
            break;
    }

    // Keep the source row's midpoint, including minimum-height clamping.
    // A midpoint exactly on a divider belongs to the lower row.
    const auto edges = [&](const Column& c) {
        return boundaries(c.cuts, minimumFraction(min.height, area.height, c.rows.size()));
    };
    const auto source = edges(column);
    const auto middle = (source[slot->row] + source[slot->row + 1]) / 2;
    const auto& adjacent = columns_[direction == Direction::left ? slot->col - 1 : slot->col + 1];
    const auto dest = edges(adjacent);
    const auto row = std::upper_bound(dest.begin() + 1, dest.end() - 1, middle) - (dest.begin() + 1);
    return adjacent.rows[row];
}

std::vector<Tile> Grid::tiles(Rect area, Minimum min) const {
    std::vector<Tile> result;
    if (size_ == 0 || area.width <= 0 || area.height <= 0)
        return result;
    result.reserve(size_);
    const auto xs = boundaries(cuts_, minimumFraction(min.width, area.width, columns_.size()));
    for (std::size_t col = 0; col < columns_.size(); ++col) {
        const auto& column = columns_[col];
        const auto ys = boundaries(column.cuts, minimumFraction(min.height, area.height, column.rows.size()));
        const double left = area.x + area.width * xs[col];
        const double right = area.x + area.width * xs[col + 1];
        for (std::size_t row = 0; row < column.rows.size(); ++row) {
            const double top = area.y + area.height * ys[row];
            const double bottom = area.y + area.height * ys[row + 1];
            result.push_back({column.rows[row], {left, top, right - left, bottom - top}});
        }
    }
    return result;
}

} // namespace ultrawide
