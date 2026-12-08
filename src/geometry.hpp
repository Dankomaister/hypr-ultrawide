#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace ultrawide {

using Id = std::uintptr_t;

struct Rect {
    double x, y, width, height;
    bool operator==(const Rect&) const = default;
};

struct Tile {
    Id id;
    Rect box;
    bool operator==(const Tile&) const = default;
};

struct Minimum {
    double width = 320, height = 180;
};

// A pointer edge moves in global coordinates. Automatic takes a size delta
// from a keyboard command, where positive means grow the selected tile.
enum class Edge { none, leading, trailing, automatic };
enum class Direction { left, right, up, down };

class Grid {
  public:
    void setMaxColumns(std::size_t count);
    void add(Id id);
    void remove(Id id);
    void swap(Id first, Id second); // Also replaces a single resident in a cross-space swap.
    void equalize();
    bool resize(Id id, Rect area, Minimum min, Edge horizontal, Edge vertical, double dx, double dy);
    [[nodiscard]] std::optional<Id> neighbour(Id id, Direction direction, Rect area, Minimum min = {}) const;
    [[nodiscard]] std::vector<Tile> tiles(Rect area, Minimum min = {}) const;

  private:
    struct Column {
        std::vector<Id> rows;
        std::vector<double> cuts; // Interior boundaries as fractions of workspace height.
    };
    struct Slot { std::size_t col, row; };

    [[nodiscard]] std::optional<Slot> locate(Id id) const;
    void rebalance();
    std::size_t maxColumns_ = 4;
    std::size_t size_ = 0;
    std::vector<Column> columns_;
    std::vector<double> cuts_;
};

} // namespace ultrawide
