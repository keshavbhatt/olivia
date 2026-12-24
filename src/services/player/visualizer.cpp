#include "services/player/visualizer.h"

#include "services/logging.h"
#include "services/player/mpv_handle.h"
#include "services/player/mpv_library.h"

#include <algorithm>
#include <array>
#include <cmath>

using namespace Qt::StringLiterals;

namespace olivia::services {

namespace {

constexpr int kSpectrumRows = Visualizer::kBarRows + Visualizer::kColourRows;
constexpr int kWide = Visualizer::kColumns;
constexpr int kTall = kSpectrumRows + Visualizer::kWaveRows;
constexpr int kStride = kWide * 4;
// mpv wants the surface and its lines on 64-byte boundaries.
constexpr size_t kAlign = 64;

/// A pixel counts as drawn when any colour is clearly on.
bool lit(uint32_t pixel)
{
    constexpr uint32_t kThreshold = 0x40;
    return (pixel & 0xFFU) > kThreshold || ((pixel >> 8U) & 0xFFU) > kThreshold ||
           ((pixel >> 16U) & 0xFFU) > kThreshold;
}

/// rgb0 in memory is R, G, B, then a byte not used.
int red(uint32_t pixel)
{
    return int(pixel & 0xFFU);
}
int green(uint32_t pixel)
{
    return int((pixel >> 8U) & 0xFFU);
}
int blue(uint32_t pixel)
{
    return int((pixel >> 16U) & 0xFFU);
}

} // namespace

Visualizer::Visualizer(MpvHandle* mpv, QObject* parent)
    : QObject(parent)
    , m_mpv(mpv)
    , m_levels(kColumns, 0.0F)
{
    // Room to start the surface on an aligned address.
    m_pixels.resize(size_t(kWide) * kTall + kAlign / sizeof(uint32_t));
}

Visualizer::~Visualizer()
{
    freeContext();
}

bool Visualizer::isAvailable() const
{
    return m_mpv != nullptr && m_mpv->isValid() && m_mpv->library() != nullptr &&
           m_mpv->library()->api().hasRender();
}

QString Visualizer::graph()
{
    const QString rate = QString::number(kRate);
    // The spectrum: a constant-Q transform from 40 Hz to 15 kHz, where music is. Tilted first,
    // 3.6 dB more an octave up, as music has less in each octave than in the one below: drawn as
    // it is, the right third of the picture stays nearly empty. Its time window is long for the
    // bass and short for the treble (tlength), with a quick attack. Under the bars FFmpeg draws
    // each column's full colour in rows of their own (the axis, without its labels), which is
    // where the colour is read. The bars fade from their foot to their tip in a straight line,
    // which is how their heights are read finer than a row.
    // The wave: from a mono mix at 8 kHz (its 64 columns show no more), on a square-root scale so
    // that quiet passages still move. Both at one rate: two rates made the overlay give about five
    // pictures a second. The spectrum is the overlay's main input, so its frames start with the
    // sound and mpv cuts none of it; eof_action=endall ends the pictures with the sound, and there
    // is no fps filter, as that one goes on after the end.
    // Both are stamped one picture early (setpts=PTS-1): showcqt makes one more picture after the
    // sound's end, and mpv waits for it when the graph is built again. One picture early it falls
    // on the end. It also makes up for the picture that what shows them is behind.
    return u"[aid1]asplit[ao][rbv];[rbv]aformat=channel_layouts=stereo,asplit[rbc][rbw];"
           "[rbc]firequalizer=gain='pow(f/1000,0.6)'"
           ":scale=linlin:wfunc=tukey:zero_phase=on:fft2=on,"
           "showcqt=fps="_s +
           rate + u":size="_s + QString::number(kWide) + u'x' + QString::number(kSpectrumRows) +
           u":bar_h="_s + QString::number(kBarRows) + u":axis_h="_s + QString::number(kColourRows) +
           u":sono_h=0:axis=0:count=1:fcount=1:bar_g=2:bar_v=20:sono_g=4:sono_v=17:tc=0.33:attack=0.033"
           ":basefreq=40:endfreq=15000"
           ":tlength='st(0,0.17);384*tc/(384/ld(0)+tc*f/(1-ld(0)))+384*tc/(tc*f/ld(0)+384/(1-ld(0)))',"
           "setpts=PTS-1,pad="_s +
           QString::number(kWide) + u':' + QString::number(kTall) +
           u"[rbcv];[rbw]aformat=channel_layouts=mono:sample_rates=8000,showwaves=s="_s +
           QString::number(kWaveColumns) + u'x' + QString::number(kWaveRows) +
           u":mode=line:scale=sqrt:colors=white:rate="_s + rate +
           u",setpts=PTS-1[rbwv];[rbcv][rbwv]overlay=x=0:y="_s + QString::number(kSpectrumRows) +
           u":format=rgb:eof_action=endall[vo]"_s;
}

void Visualizer::want(const QObject* asker, Mode mode)
{
    if (mode == Mode::Off) {
        m_wanted.remove(asker);
    } else {
        m_wanted.insert(asker, mode);
    }
    const QList<Mode> wanted = m_wanted.values();
    m_mode = wanted.isEmpty() ? Mode::Off : wanted.constFirst();
}

bool Visualizer::prepare()
{
    return !m_refused && ensureContext();
}

bool Visualizer::ensureContext()
{
    if (m_context != nullptr) {
        return true;
    }
    if (!isAvailable()) {
        return false;
    }
    const MpvLibrary::Api& api = m_mpv->library()->api();
    char swApi[] = MPV_RENDER_API_TYPE_SW;
    std::array<mpv_render_param, 2> params{{
        {MPV_RENDER_PARAM_API_TYPE, static_cast<void*>(swApi)},
        {MPV_RENDER_PARAM_INVALID, nullptr},
    }};
    const int result = api.renderCreate(&m_context, m_mpv->raw(), params.data());
    if (result < 0) {
        qCWarning(lcVisualizer) << "no software render context:" << m_mpv->errorString(result);
        m_context = nullptr;
        return false;
    }
    api.renderSetUpdateCallback(m_context, &Visualizer::renderWakeup, this);
    // mpv takes any graph and reports one FFmpeg refuses only in its log, then plays on
    // without it: no picture would ever come.
    connect(m_mpv, &MpvHandle::logMessage, this,
            [this](const QString& level, const QString& prefix, const QString& text) {
                if (!m_refused && prefix == u"lavfi" && (level == u"error" || level == u"fatal")) {
                    qCWarning(lcVisualizer) << "the player refused the graph:" << text;
                    m_refused = true;
                }
            });
    return true;
}

void Visualizer::freeContext()
{
    if (m_context == nullptr) {
        return;
    }
    if (m_mpv != nullptr) {
        const MpvLibrary::Api& api = m_mpv->library()->api();
        api.renderSetUpdateCallback(m_context, nullptr, nullptr);
        api.renderFree(m_context);
    }
    m_context = nullptr;
}

void Visualizer::renderWakeup(void* data)
{
    auto* self = static_cast<Visualizer*>(data);
    if (!self->m_wakePending.exchange(true)) {
        QMetaObject::invokeMethod(self, &Visualizer::renderFrame, Qt::QueuedConnection);
    }
}

void Visualizer::renderFrame()
{
    m_wakePending = false;
    if (m_context == nullptr || m_mpv == nullptr) {
        return;
    }
    const MpvLibrary::Api& api = m_mpv->library()->api();
    if ((api.renderUpdate(m_context) & MPV_RENDER_UPDATE_FRAME) == 0) {
        return;
    }
    std::array<int, 2> size{kWide, kTall};
    char format[] = "rgb0";
    size_t stride = kStride;
    int noBlock = 0;
    // Every frame is taken, drawn or not: mpv holds its video thread up to 200 ms on a frame
    // nobody takes, which delays the first sound of every song by that much.
    int skip = m_mode == Mode::Off ? 1 : 0;
    void* target = const_cast<uint32_t*>(surface());
    std::array<mpv_render_param, 7> params{{
        {MPV_RENDER_PARAM_SW_SIZE, size.data()},
        {MPV_RENDER_PARAM_SW_FORMAT, static_cast<void*>(format)},
        {MPV_RENDER_PARAM_SW_STRIDE, &stride},
        {MPV_RENDER_PARAM_SW_POINTER, target},
        {MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME, &noBlock},
        {MPV_RENDER_PARAM_SKIP_RENDERING, &skip},
        {MPV_RENDER_PARAM_INVALID, nullptr},
    }};
    if (api.renderRender(m_context, params.data()) < 0 || skip != 0) {
        return;
    }
    if (m_mode == Mode::Wave) {
        m_colours.clear();
        readWave();
    } else {
        readSpectrum();
    }
    Q_EMIT levelsChanged(m_levels, m_colours);
}

const uint32_t* Visualizer::surface() const
{
    const auto address = reinterpret_cast<uintptr_t>(m_pixels.data());
    return reinterpret_cast<const uint32_t*>((address + kAlign - 1) & ~(uintptr_t(kAlign) - 1));
}

void Visualizer::readSpectrum()
{
    // Each bar is its column's colour at its foot, fading in a straight line to nothing at its
    // tip; a row at height t (0 at the foot, 1 at the top) holds colour * (1 - t / h). So the
    // sum of a column over its rows, against its full colour, gives h finer than a row: about
    // h * rows / 2 while the bar is shorter than the picture, rows - (rows + 1) / (2 * h) once
    // it reaches the top row.
    constexpr float kRows = Visualizer::kBarRows;
    // Found against the same sound drawn eight times as tall: the sum of a short bar's rows
    // comes out about three quarters of a row short.
    constexpr float kShortBy = 0.75F;
    const uint32_t* pixels = surface();
    m_levels.resize(kColumns);
    m_colours.resize(kColumns);
    for (int x = 0; x < kColumns; ++x) {
        const uint32_t foot = pixels[(kBarRows * kWide) + x];
        const int r = red(foot);
        const int g = green(foot);
        const int b = blue(foot);
        m_colours[x] = 0xFF000000U | (uint(r) << 16U) | (uint(g) << 8U) | uint(b);
        // The brightest of the three carries the fade with the least rounding.
        const int strongest = std::max({r, g, b});
        if (strongest == 0) {
            m_levels[x] = 0;
            continue;
        }
        const int shift = strongest == r ? 0 : strongest == g ? 8 : 16;
        int sum = 0;
        for (int y = 0; y < kBarRows; ++y) {
            sum += int((pixels[(y * kWide) + x] >> unsigned(shift)) & 0xFFU);
        }
        const float share = float(sum) / float(strongest);
        const bool full = ((pixels[x] >> unsigned(shift)) & 0xFFU) != 0;
        m_levels[x] =
            full ? (kRows + 1) / (2 * std::max(kRows - share, 0.5F)) : ((2 * share) + kShortBy) / kRows;
    }
}

void Visualizer::readWave()
{
    // showwaves draws a line from the middle to each sample: the sample is the lit row farthest
    // from the middle.
    constexpr float kMiddle = (kWaveRows - 1) / 2.0F;
    const uint32_t* pixels = surface();
    m_levels.resize(kWaveColumns);
    for (int x = 0; x < kWaveColumns; ++x) {
        float farthest = kMiddle;
        for (int y = 0; y < kWaveRows; ++y) {
            if (lit(pixels[((kSpectrumRows + y) * kWide) + x]) &&
                std::abs(float(y) - kMiddle) > std::abs(farthest - kMiddle)) {
                farthest = float(y);
            }
        }
        m_levels[x] = 1.0F - (farthest / float(kWaveRows - 1));
    }
}

} // namespace olivia::services
