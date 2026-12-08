#include "geometry.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <random>
#include <set>
#include <source_location>
#include <stdexcept>
#include <string>

using namespace ultrawide;
namespace {

constexpr Rect screen{0, 0, 5120, 1440};
constexpr double tolerance = 1e-7;
constexpr auto leading = Edge::leading, trailing = Edge::trailing, none = Edge::none, automatic = Edge::automatic;

void check(bool condition, std::source_location at = std::source_location::current()) {
    if (!condition)
        throw std::runtime_error(std::string(at.function_name()) + " at line " + std::to_string(at.line()));
}

void near(double actual, double expected, std::source_location at = std::source_location::current()) {
    if (std::abs(actual - expected) > tolerance || !std::isfinite(actual))
        throw std::runtime_error("line " + std::to_string(at.line()) + ": expected " + std::to_string(expected) +
                                 ", got " + std::to_string(actual));
}

Grid open(std::size_t n) {
    Grid grid;
    for (Id id = 1; id <= n; ++id)
        grid.add(id);
    return grid;
}

Rect box(const std::vector<Tile>& tiles, Id id) {
    const auto it = std::ranges::find(tiles, id, &Tile::id);
    check(it != tiles.end());
    return it->box;
}

// Walk in column-major order and check every *shared* edge. This proves
// coverage and disjoint interiors without quadratic pairwise intersections.
void partition(const std::vector<Tile>& tiles, Rect area, std::size_t cap, Minimum min) {
    if (tiles.empty())
        return;
    std::set<Id> seen;
    const auto count = std::min(cap, tiles.size());
    const double minW = std::min(std::max(1.0, min.width), area.width / static_cast<double>(count));
    double left = area.x, sumWidths = 0;
    std::size_t i = 0;
    for (std::size_t col = 0; col < count; ++col) {
        const auto rows = tiles.size() / count + (col >= count - tiles.size() % count ? 1U : 0U);
        const double minH = std::min(std::max(1.0, min.height), area.height / static_cast<double>(rows));
        double top = area.y, sumHeights = 0;
        const double width = tiles.at(i).box.width;
        for (std::size_t row = 0; row < rows; ++row, ++i) {
            const auto& [id, r] = tiles.at(i);
            check(seen.insert(id).second);
            near(r.x, left);
            near(r.y, top);
            near(r.width, width);
            check(r.width > 0 && r.height > 0);
            check(r.width >= minW - tolerance && r.height >= minH - tolerance);
            check(r.x >= area.x - tolerance && r.y >= area.y - tolerance);
            check(r.x + r.width <= area.x + area.width + tolerance);
            check(r.y + r.height <= area.y + area.height + tolerance);
            top += r.height;
            sumHeights += r.height / area.height;
        }
        near(top, area.y + area.height);
        near(sumHeights, 1);
        left += width;
        sumWidths += width / area.width;
    }
    near(left, area.x + area.width);
    near(sumWidths, 1);
    check(i == tiles.size());
}

void distribution() {
    Grid grid;
    check(grid.tiles(screen).empty());
    for (Id id = 1; id <= 24; ++id) {
        grid.add(id);
        const auto tiles = grid.tiles(screen);
        check(tiles.size() == id);
        partition(tiles, screen, 4, {});
        const auto cols = std::min<Id>(id, 4);
        const auto col = id <= 4 ? id - 1 : 3 - (id - 1) % 4;
        const auto newBox = box(tiles, id);
        near(newBox.width, screen.width / static_cast<double>(cols));
        near(newBox.x, static_cast<double>(col) * newBox.width);
        near(newBox.y + newBox.height, screen.height);
        grid.add(id);
        check(tiles == grid.tiles(screen));
    }
    const auto arranged = open(8).tiles(screen);
    const std::array<Id, 8> order{1, 8, 2, 7, 3, 6, 4, 5};
    for (std::size_t i = 0; i < order.size(); ++i)
        check(arranged[i].id == order[i]);
    for (Id id = 1; id <= 24; ++id) {
        grid.remove(id);
        const auto tiles = grid.tiles(screen);
        check(tiles.size() == 24 - id);
        partition(tiles, screen, 4, {});
    }
}

void resizeAndMembership() {
    auto grid = open(7);
    const auto before = grid.tiles(screen);
    check(grid.resize(3, screen, {}, leading, trailing, 210, 105));
    const auto after = grid.tiles(screen);
    for (const Id id : {1, 4, 5})
        check(box(before, id) == box(after, id));
    for (const Id id : {2, 7})
        near(box(after, id).width, box(before, id).width + 210);
    for (const Id id : {3, 6}) {
        near(box(after, id).x, box(before, id).x + 210);
        near(box(after, id).width, box(before, id).width - 210);
    }
    near(box(after, 3).height, box(before, 3).height + 105);
    near(box(after, 6).y, box(before, 6).y + 105);
    check(grid.resize(6, screen, {}, none, leading, 999, -75));
    near(box(grid.tiles(screen), 6).y, box(after, 6).y - 75);
    check(grid.resize(4, screen, {}, automatic, none, 100, 999));
    near(box(grid.tiles(screen), 4).width, box(after, 4).width + 100);
    check(grid.resize(5, screen, {}, none, automatic, 0, 55));
    near(box(grid.tiles(screen), 5).height, box(after, 5).height + 55);
    check(!grid.resize(1, screen, {}, leading, leading, 10, 10));

    const auto manual = grid.tiles(screen);
    grid.add(8); // Only column one gains a row.
    for (const Id id : {2, 3, 4, 5, 6, 7})
        check(box(grid.tiles(screen), id) == box(manual, id));
    grid.remove(8);
    check(grid.tiles(screen) == manual);

    grid.remove(4); // Donate the bottom row of column two to column four.
    const auto closed = grid.tiles(screen);
    check(box(closed, 3) == box(manual, 3) && box(closed, 6) == box(manual, 6));
    near(box(closed, 5).height, 720);
    near(box(closed, 7).y, 720);
    near(box(closed, 2).height, 1440);
    near(box(closed, 2).width, box(manual, 2).width);
    grid.equalize();
    const auto equal = grid.tiles(screen);
    for (const auto& t : equal)
        near(t.box.width, 1280);
    near(box(equal, 3).height, 720);
    grid.remove(2);
    grid.remove(3);
    check(grid.resize(1, screen, {}, trailing, none, 300, 0));
    grid.remove(1);
    for (const auto& tile : grid.tiles(screen))
        near(tile.box.width, screen.width / 3);
    auto two = open(2);
    two.resize(1, screen, {}, trailing, none, 600, 0);
    two.add(3);
    near(box(two.tiles(screen), 1).width, screen.width / 3);
}

void directionalMovement() {
    using enum Direction;
    for (const Rect area : {Rect{0, 0, 2562, 901}, Rect{-2561, -130, 2562, 901},
                            Rect{195.25, 99.5, 1920 / 1.25, 1080 / 1.25}}) {
        auto grid = open(8);
        const auto next = [&](Id id, Direction dir) { return grid.neighbour(id, dir, area); };
        // The first area's x=640.5 and y=450.5 dividers made the old
        // rounded half-pixel probe hit its own tile moving left or up.
        check(next(2, left) == 1 && next(1, right) == 2);
        check(next(8, up) == 1 && next(1, down) == 8);
        check(!next(1, left) && !next(1, up) && !next(5, right) && !next(5, down));
        check(!next(99, right));
        grid.remove(8); // Column one spans the full height; its midpoint is on a divider.
        check(next(1, right) == 7 && next(7, left) == 1);
        check(!next(1, up) && !next(1, down));
        check(grid.resize(2, area, {}, trailing, trailing, 31.25, 42.75));
        check(next(1, right) == 2 && next(2, down) == 7 && next(7, up) == 2);
        grid.swap(1, 2);
        check(next(2, right) == 1 && next(7, left) == 2);
        // A shorter monitor forces both rows to half-height; returning
        // restores the preferred divider and the original neighbour choice.
        check(grid.neighbour(2, right, {-900, 120, 800, 250}) == 7);
        check(next(2, right) == 1);
    }
    const auto single = open(1);
    for (auto dir : {left, right, up, down})
        check(!single.neighbour(1, dir, screen));
    check(!Grid{}.neighbour(1, left, screen));
}

void sizingLimitsAndMonitors() {
    auto grid = open(8);
    grid.resize(1, screen, {}, trailing, trailing, 1e300, -1e300);
    const auto manual = grid.tiles(screen);
    near(box(manual, 2).width, 320);
    near(box(manual, 1).height, 180);
    check(!grid.resize(1, screen, {}, trailing, trailing, 1e300, -1e300));
    check(!grid.resize(1, screen, {}, trailing, trailing, NAN, INFINITY));
    const Rect tiny{-123.5, 7, 20, 9.5};
    partition(grid.tiles(tiny), tiny, 4, {});
    check(!grid.resize(1, tiny, {}, trailing, trailing, 25, -25));
    check(grid.tiles(screen) == manual);
    check(grid.tiles({0, 0, 0, 15}).empty());

    const std::array<std::pair<double,double>, 6> modes{{
        {1920,1080}, {2560,1440}, {3440,1440}, {3840,2160}, {5120,1440}, {7680,2160}
    }};
    for (const auto& [width, height] : modes) {
        for (double scale : {1.0, 1.25, 1.5, 2.0}) {
            // Reserve a panel, asymmetric outer gaps, and an offset monitor origin.
            const Rect work{-2048.5 + 13, 127.25 + 42, width / scale - 31, height / scale - 54};
            const auto result = grid.tiles(work);
            partition(result, work, 4, {});
            for (int repeat = 0; repeat < 15; ++repeat)
                check(result == grid.tiles(work));
            // Adjacent global endpoints must still meet after rounding to pixels.
            for (std::size_t i = 0; i < result.size(); i += 2) {
                const Rect a = result[i].box, b = result[i+1].box;
                near(std::round(a.y + a.height), std::round(b.y));
                if (i + 2 < result.size())
                    near(std::round(a.x + a.width), std::round(result[i+2].box.x));
            }
        }
    }
    check(grid.tiles(screen) == manual);
    // Constrained display: a drag may change only its two visible neighbours.
    const Rect narrow{0, 0, 1850, 1440};
    const auto constrained = grid.tiles(narrow);
    check(grid.resize(4, narrow, {}, leading, none, 10, 0));
    for (const Id id : {1, 8, 2, 7}) {
        check(box(constrained, id) == box(grid.tiles(narrow), id));
        check(box(manual, id) == box(grid.tiles(screen), id));
    }
}

void reorderAndTransfer() {
    auto a = open(8);
    Grid b;
    b.add(90);
    b.add(91);
    a.resize(3, screen, {}, trailing, trailing, 100, -90);
    const auto before = a.tiles(screen), other = b.tiles(screen);
    a.swap(3, 8);
    check(box(before, 3) == box(a.tiles(screen), 8));
    check(box(before, 8) == box(a.tiles(screen), 3));
    check(other == b.tiles(screen));
    a.swap(8, 90);
    b.swap(90, 8);
    check(box(a.tiles(screen), 90) == box(before, 3));
    check(box(b.tiles(screen), 8) == box(other, 90));
    const auto independent = a.tiles(screen);
    b.remove(8);
    b.equalize();
    check(independent == a.tiles(screen));
    a.setMaxColumns(3);
    partition(a.tiles(screen), screen, 3, {});
    a.setMaxColumns(7);
    partition(a.tiles(screen), screen, 7, {});
    a.setMaxColumns(0);
    partition(a.tiles(screen), screen, 1, {});
    auto large = open(2049);
    partition(large.tiles(screen), screen, 4, {});
    large.setMaxColumns(64);
    partition(large.tiles(screen), screen, 64, {});
}

void checkLocalResize(const std::vector<Tile>& before, const std::vector<Tile>& after, Id id,
                      Rect area, Edge x, Edge y) {
    const Rect source = box(before, id);
    auto divider = [](Edge edge, double start, double length, double end) {
        if (edge == automatic)
            edge = std::abs(start + length - end) < tolerance ? leading : trailing;
        if (edge == leading)
            return start;
        if (edge == trailing)
            return start + length;
        return std::numeric_limits<double>::infinity();
    };
    const double dx = divider(x, source.x, source.width, area.x + area.width);
    const double dy = divider(y, source.y, source.height, area.y + area.height);
    for (std::size_t i = 0; i < before.size(); ++i) {
        const auto a = before[i].box, b = after.at(i).box;
        check(before[i].id == after[i].id);
        if (std::abs(a.x - dx) > tolerance && std::abs(a.x + a.width - dx) > tolerance) {
            near(a.x, b.x);
            near(a.width, b.width);
        }
        if (a.x != source.x || (std::abs(a.y - dy) > tolerance && std::abs(a.y + a.height - dy) > tolerance)) {
            near(a.y, b.y);
            near(a.height, b.height);
        }
    }
}

void randomized() {
    constexpr unsigned seed = 0x49C011;
    std::mt19937 rng(seed);
    constexpr std::array edges{leading, trailing, none, automatic};
    std::vector<Id> live;
    Grid grid;
    std::size_t cap = 4;
    Id next = 0;
    Rect area = screen;
    Minimum min;
    for (int step = 0; step < 20000; ++step) {
        const auto choose = [&] { return live[rng() % live.size()]; };
        const auto action = rng() % 10;
        if (live.empty() || (action < 3 && live.size() < 150)) {
            live.push_back(++next);
            grid.add(next);
        } else if (action < 5) {
            const auto id = choose();
            grid.remove(id);
            std::erase(live, id);
        } else if (action == 5) {
            cap = 1 + rng() % 12;
            grid.setMaxColumns(cap);
        } else if (action == 6) {
            const auto first = choose();
            const auto second = choose();
            grid.swap(first, second);
        } else if (action == 7) {
            area = {-4800.5 + rng() % 6000, -1800.25 + rng() % 3000,
                    0.25 + rng() % 7680, 0.5 + rng() % 2160};
            min = {1.0 + rng() % 500, 1.0 + rng() % 300};
        } else if (action == 8 && rng() % 4 == 0) {
            grid.equalize();
        } else {
            const double dx = static_cast<int>(rng() % 8000) - 4000;
            const double dy = static_cast<int>(rng() % 4000) - 2000;
            const auto id = choose();
            const auto x = edges[rng() % 4];
            const auto y = edges[rng() % 4];
            const auto before = grid.tiles(area, min);
            grid.resize(id, area, min, x, y, dx, dy);
            checkLocalResize(before, grid.tiles(area, min), id, area, x, y);
        }
        const auto tiles = grid.tiles(area, min);
        check(tiles == grid.tiles(area, min));
        partition(tiles, area, cap, min);
        std::set<Id> ids;
        for (const auto& tile : tiles)
            ids.insert(tile.id);
        check(ids == std::set<Id>(live.begin(), live.end()));
    }
}
} // namespace

int main() {
    try {
        distribution();
        resizeAndMembership();
        directionalMovement();
        sizingLimitsAndMonitors();
        reorderAndTransfer();
        randomized();
        std::cout << "Geometry passed: deterministic cases and 20,000 seeded mutations.\n";
    } catch (const std::exception& e) {
        std::cerr << "Geometry failed: " << e.what() << '\n';
        return 1;
    }
}
