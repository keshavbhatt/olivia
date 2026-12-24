#include "ui/cover_colours.h"

#include <QColor>
#include <QImage>

#include <algorithm>
#include <array>
#include <cmath>

namespace olivia::ui {

namespace {

constexpr int kSide = 64;
constexpr int kBins = 36;
constexpr int kDegrees = 360 / kBins;
/// Two hues closer than this read as one.
constexpr int kApart = 50;
constexpr double kLeastSaturation = 24;
constexpr double kMostSaturation = 72;
/// The share of the picture that must have a colour for it to count as coloured.
constexpr double kColoured = 0.04;
/// How much of the main hue's weight the second one needs.
constexpr double kNoticed = 0.03;

struct Bin
{
    double weight = 0;
    double saturation = 0;
    double x = 0;
    double y = 0;
};

using Bins = std::array<Bin, kBins>;

int turn(int from, int to)
{
    const int way = std::abs(from - to) % kBins;
    return std::min(way, kBins - way) * kDegrees;
}

/// With its neighbours, so that a hue on the border of two bins is not halved.
double weightAround(const Bins& bins, int at)
{
    const auto bin = [&bins](int i) { return bins.at(static_cast<size_t>((i + kBins) % kBins)).weight; };
    return bin(at) + ((bin(at - 1) + bin(at + 1)) / 2);
}

double hueOf(const Bin& bin)
{
    const double hue = std::atan2(bin.y, bin.x) * 180.0 / M_PI;
    return hue < 0 ? hue + 360 : hue;
}

} // namespace

Dyestuff coloursOf(const QImage& cover)
{
    const QImage small = cover.scaled(kSide, kSide, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                             .convertToFormat(QImage::Format_RGB32);
    Bins bins;
    double all = 0;
    for (int y = 0; y < small.height(); ++y) {
        for (int x = 0; x < small.width(); ++x) {
            const QColor colour = small.pixelColor(x, y);
            const double saturation = std::max(0.0, static_cast<double>(colour.hslSaturationF()));
            const double lightness = static_cast<double>(colour.lightnessF());
            // How much colour the eye sees: none in black, white and grey.
            const double seen = saturation * (1 - std::abs((2 * lightness) - 1));
            all += 1;
            if (seen < 0.08 || colour.hslHue() < 0) {
                continue;
            }
            Bin& bin = bins.at(static_cast<size_t>(colour.hslHue() / kDegrees % kBins));
            const double angle = static_cast<double>(colour.hslHueF()) * 2 * M_PI;
            bin.weight += seen;
            bin.saturation += seen * saturation * 100;
            bin.x += seen * std::cos(angle);
            bin.y += seen * std::sin(angle);
        }
    }

    int main = 0;
    double sum = 0;
    for (int i = 0; i < kBins; ++i) {
        sum += bins.at(static_cast<size_t>(i)).weight;
        if (weightAround(bins, i) > weightAround(bins, main)) {
            main = i;
        }
    }
    if (all <= 0 || sum / all < kColoured) {
        return {.hue = kOwnColours.hue, .saturation = 0, .second = kOwnColours.second};
    }

    int second = -1;
    for (int i = 0; i < kBins; ++i) {
        const bool stands =
            turn(i, main) >= kApart && weightAround(bins, i) > kNoticed * weightAround(bins, main);
        if (stands && (second < 0 || weightAround(bins, i) > weightAround(bins, second))) {
            second = i;
        }
    }
    const Bin& most = bins.at(static_cast<size_t>(main));
    const double hue = most.weight > 0 ? hueOf(most) : main * kDegrees;
    const bool other = second >= 0 && bins.at(static_cast<size_t>(second)).weight > 0;
    return {.hue = std::round(hue),
            .saturation = std::clamp(most.weight > 0 ? most.saturation / most.weight : 0, kLeastSaturation,
                                     kMostSaturation),
            .second = std::round(other ? hueOf(bins.at(static_cast<size_t>(second))) : hue)};
}

} // namespace olivia::ui
