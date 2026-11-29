#ifndef AOCUTILS_DRAW
#define AOCUTILS_DRAW

// Draws a character grid (a puzzle map) as an SVG file, which opens in any browser. No
// dependencies, unlike Plot.h. Positions are {x, y}: x is the column, y the row, row 0 at the top,
// as InputFile::getGridValue
#include <algorithm>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace AoCUtils::draw
{
    using Point = std::pair<int, int>;

    // Colors are anything SVG accepts: "red", "#ff0000", "rgb(255,0,0)"
    class Map {
        private:
            std::vector<std::vector<char>> cells;
            int width = 0;
            int height = 0;
            int cellSize;
            bool showLabels = false;
            std::map<char, std::string> colors = {{'.', "#eeeeee"}, {'#', "#333333"}, {' ', "#ffffff"}};
            std::vector<std::pair<std::vector<Point>, std::string>> highlights;
            std::vector<std::pair<std::vector<Point>, std::string>> paths;
            std::vector<std::pair<Point, std::string>> marks;

            void checkInside(const Point &p) const {
                if (p.first < 0 || p.first >= width || p.second < 0 || p.second >= height) {
                    throw std::out_of_range("Point {" + std::to_string(p.first) + ", " +
                                            std::to_string(p.second) + "} is outside the map");
                }
            }

            static std::string escape(const std::string &text) {
                std::string out;
                for (char c : text) {
                    if (c == '&') out += "&amp;";
                    else if (c == '<') out += "&lt;";
                    else if (c == '>') out += "&gt;";
                    else if (c == '"') out += "&quot;";
                    else out += c;
                }
                return out;
            }

            // Pixel position of the center of a column or row
            double center(int index) const { return (index + 0.5) * cellSize; }

        public:
            // Parameters:
            //  - grid: rows of characters, ex. InputFile::get2DArray(). Rows may differ in length
            //  - size: width and height of one cell, in pixels
            Map(std::vector<std::vector<char>> grid, int size = 20) : cells(std::move(grid)), cellSize(size) {
                if (cellSize <= 0) throw std::invalid_argument("Cell size must be positive");
                height = static_cast<int>(cells.size());
                for (const std::vector<char> &row : cells) {
                    width = std::max(width, static_cast<int>(row.size()));
                }
            }

            // Color of every cell holding this character. Characters with no color get one from a palette
            void color(char character, const std::string &value) { colors[character] = value; }

            // Writes each character inside its cell, readable on small maps
            void labels(bool show = true) { showLabels = show; }

            // Tints a set of cells. Takes any container of Points, ex. std::set<Point> of visited cells
            template <typename Points>
            void highlight(const Points &points, const std::string &value) {
                std::vector<Point> added(points.begin(), points.end());
                for (const Point &p : added) checkInside(p);
                highlights.emplace_back(std::move(added), value);
            }

            // Line through the centers of the cells, in order
            void path(const std::vector<Point> &points, const std::string &value) {
                for (const Point &p : points) checkInside(p);
                paths.emplace_back(points, value);
            }

            // Dot on one cell, ex. a start or end position
            void mark(const Point &point, const std::string &value) {
                checkInside(point);
                marks.emplace_back(point, value);
            }

            // The drawing as SVG text. Layers, bottom up: cells, highlights, paths, marks, labels
            std::string svg() const {
                static const char *palette[] = {"#4e79a7", "#f28e2b", "#59a14f", "#e15759",
                                                "#b07aa1", "#76b7b2", "#edc948", "#9c755f"};
                std::map<char, std::string> used = colors;
                size_t next = 0;

                std::ostringstream out;
                out << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << width * cellSize
                    << "\" height=\"" << height * cellSize << "\" shape-rendering=\"crispEdges\">\n";

                auto rect = [&](int x, int y, const std::string &fill, const char *extra) {
                    out << "<rect x=\"" << x * cellSize << "\" y=\"" << y * cellSize << "\" width=\"" << cellSize
                        << "\" height=\"" << cellSize << "\" fill=\"" << escape(fill) << "\"" << extra << "/>\n";
                };

                for (int y = 0; y < height; y++) {
                    for (int x = 0; x < static_cast<int>(cells[y].size()); x++) {
                        char c = cells[y][x];
                        if (!used.count(c)) used[c] = palette[next++ % (sizeof(palette) / sizeof(*palette))];
                        rect(x, y, used[c], "");
                    }
                }

                for (const auto &[points, value] : highlights) {
                    for (const Point &p : points) rect(p.first, p.second, value, " fill-opacity=\"0.6\"");
                }

                for (const auto &[points, value] : paths) {
                    out << "<polyline fill=\"none\" stroke=\"" << escape(value) << "\" stroke-width=\""
                        << cellSize / 4.0 << "\" shape-rendering=\"auto\" points=\"";
                    for (const Point &p : points) out << center(p.first) << "," << center(p.second) << " ";
                    out << "\"/>\n";
                }

                for (const auto &[p, value] : marks) {
                    out << "<circle cx=\"" << center(p.first) << "\" cy=\"" << center(p.second) << "\" r=\""
                        << cellSize * 0.35 << "\" fill=\"" << escape(value) << "\" shape-rendering=\"auto\"/>\n";
                }

                if (showLabels) {
                    // White with a dark outline, so it reads on light and dark cells
                    out << "<g font-family=\"monospace\" font-size=\"" << cellSize * 0.7
                        << "\" text-anchor=\"middle\" fill=\"white\" stroke=\"black\""
                        << " stroke-width=\"" << cellSize * 0.1 << "\" paint-order=\"stroke\" shape-rendering=\"auto\">\n";
                    for (int y = 0; y < height; y++) {
                        for (int x = 0; x < static_cast<int>(cells[y].size()); x++) {
                            // Only printable ASCII, so the file stays valid XML
                            if (cells[y][x] <= ' ' || cells[y][x] > '~') continue;
                            out << "<text x=\"" << center(x) << "\" y=\"" << center(y) << "\" dy=\"0.35em\">"
                                << escape(std::string(1, cells[y][x])) << "</text>\n";
                        }
                    }
                    out << "</g>\n";
                }

                out << "</svg>\n";
                return out.str();
            }

            // Writes the SVG to a file, ex. "day06.svg"
            void save(const std::string &fileName) const {
                std::ofstream file(fileName);
                file << svg();
                file.close();
                if (!file) throw std::runtime_error("Could not write file: " + fileName);
            }
    };
} // namespace AoCUtils::draw

#endif /*AOCUTILS_DRAW*/
