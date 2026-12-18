// SPDX-License-Identifier: GPL-3.0-only
#include "fermataplot.h"
#include "fermataviewmodel.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <algorithm>
#include <cmath>

using namespace mu::appshell;

static bool blackKey(int pitch)
{
    constexpr bool black[] = { false, true, false, true, false, false, true, false, true, false, true, false };
    return black[pitch % 12];
}

static const QColor NOTE_COLORS[] = {
    QColor("#00D9FF"), QColor("#65F58A"), QColor("#B388FF"),
    QColor("#FFB74D"), QColor("#FF70A6"), QColor("#FFE082")
};
static const QColor BACKGROUND("#101418");
static const QColor GRID("#283238");
static const QColor LABEL("#AAB8C2");

FermataPlot::FermataPlot(QQuickItem* parent) : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    setAcceptedMouseButtons(Qt::LeftButton);
}

FermataViewModel* FermataPlot::model() const
{
    return m_model;
}

void FermataPlot::setModel(FermataViewModel* model)
{
    if (m_model == model) {
        return;
    }
    if (m_model) {
        disconnect(m_model, nullptr, this, nullptr);
    }
    m_model = model;
    if (m_model) {
        connect(m_model, &FermataViewModel::frameChanged, this, [this]() { if (isVisible()) { update(); } });
        connect(m_model, &FermataViewModel::settingsChanged, this, [this]() { if (isVisible()) { update(); } });
    }
    emit modelChanged();
    update();
}

void FermataPlot::setKind(int kind)
{
    if (m_kind != kind) {
        m_kind = kind;
        emit kindChanged();
        update();
    }
}

QRectF FermataPlot::keyRect(int pitch, qreal top, qreal h) const
{
    const qreal unit = width() / 52.0;
    int whites = 0;
    for (int k = 21; k < pitch; ++k) {
        if (!blackKey(k)) {
            ++whites;
        }
    }
    if (!blackKey(pitch)) {
        return { whites * unit, top, unit, h };
    }
    const int pc = pitch % 12;
    const qreal offset = (pc == 1 || pc == 6) ? -0.10 : (pc == 3 || pc == 10) ? 0.10 : 0.0;
    const qreal w = unit * 0.64;
    return { (whites + offset) * unit - w / 2, top, w, h * 0.64 };
}

void FermataPlot::paint(QPainter* p)
{
    p->fillRect(boundingRect(), BACKGROUND);
    if (!m_model || width() < 8 || height() < 8) {
        return;
    }
    if (m_kind == 0) {
        paintPiano(p);
    } else if (m_kind == 1) {
        paintWave(p);
    } else {
        paintSpectrum(p);
    }
}

void FermataPlot::paintPiano(QPainter* p)
{
    const qreal strike = height() * 0.62;
    const qreal keyHeight = height() - strike;
    p->setPen(QPen(GRID, 1));
    for (int k = 24; k <= 108; k += 12) {
        const qreal x = keyRect(k, 0, keyHeight).left();
        p->drawLine(QPointF(x, 0), QPointF(x, strike));
    }
    for (int i = 1; i < 8; ++i) {
        const qreal y = strike * i / 8;
        p->drawLine(QPointF(0, y), QPointF(width(), y));
    }
    p->save();
    p->setClipRect(QRectF(0, 0, width(), strike));
    const double now = m_model->position();
    const double scale = strike / std::max(1.0, m_model->lookAhead());
    bool active[109] {};
    for (const auto& note : m_model->visibleNotes()) {
        if (note.pitch < 21 || note.pitch > 108) {
            continue;
        }
        const QRectF key = keyRect(note.pitch, strike, keyHeight);
        const qreal bottom = strike - (note.start - now) * scale;
        const qreal top = strike - (note.end - now) * scale;
        const QColor color = NOTE_COLORS[note.color % 6];
        QRectF bar(key.left() + key.width() * 0.12, top, key.width() * 0.76, std::max<qreal>(2, bottom - top));
        p->setPen(Qt::NoPen);
        QColor glow = color;
        glow.setAlpha(55);
        p->setBrush(glow);
        p->drawRoundedRect(bar.adjusted(-2, -1, 2, 1), 3, 3);
        p->setBrush(color);
        p->drawRoundedRect(bar, 3, 3);
        if (note.start <= now && note.end > now) {
            active[note.pitch] = true;
        }
    }
    p->restore();
    for (int pass = 0; pass < 2; ++pass) {
        for (int k = 21; k <= 108; ++k) {
            if (blackKey(k) != (pass == 1)) {
                continue;
            }
            const QRectF r = keyRect(k, strike, keyHeight).adjusted(0.5, 0, -0.5, -1);
            QLinearGradient gradient(r.topLeft(), r.bottomLeft());
            gradient.setColorAt(0, active[k] ? QColor("#19BFD4") : pass ? QColor("#434B51") : QColor("#F8FBFC"));
            gradient.setColorAt(1, active[k] ? QColor("#55E4EF") : pass ? QColor("#171C20") : QColor("#DCE5EA"));
            p->setPen(QPen(QColor("#59646B"), 0.7));
            p->setBrush(gradient);
            p->drawRoundedRect(r, 2, 2);
            if (!pass && k % 12 == 0 && m_model->setting("labels").toBool() && r.width() >= 7) {
                QFont font = p->font();
                font.setPixelSize(std::max(7, std::min(11, int(r.width()))));
                p->setFont(font);
                p->setPen(QColor("#36434B"));
                p->drawText(r, Qt::AlignHCenter | Qt::AlignBottom, QString("C%1").arg(k / 12 - 1));
            }
        }
    }
    p->setPen(QPen(QColor("#69818B"), 2));
    p->drawLine(QPointF(0, strike), QPointF(width(), strike));
}

void FermataPlot::mousePressEvent(QMouseEvent* event)
{
    if (!m_model || m_kind != 0 || event->position().y() < height() * 0.62) {
        return;
    }
    for (int pass = 1; pass >= 0; --pass) {
        for (int k = 21; k <= 108; ++k) {
            if (blackKey(k) == (pass == 1) && keyRect(k, height() * 0.62, height() * 0.38).contains(event->position())) {
                m_model->audition(k);
                event->accept();
                return;
            }
        }
    }
}

void FermataPlot::paintWave(QPainter* p)
{
    const QRectF plot = boundingRect().adjusted(32, 12, -10, -24);
    if (plot.width() < 8 || plot.height() < 8) {
        return;
    }
    const auto& analysis = m_model->analysis();
    const double ms = analysis.sampleRate > 0 ? 1000.0 * analysis.wave.size() / analysis.sampleRate
                                              : m_model->setting("waveMs").toDouble();
    const double gain = m_model->setting("gain").toDouble();
    p->setPen(QPen(GRID, 1));
    for (int i = 0; i <= 5; ++i) {
        const qreal x = plot.left() + plot.width() * i / 5;
        p->drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
    }
    for (int i = 0; i <= 4; ++i) {
        const qreal y = plot.top() + plot.height() * i / 4;
        p->setPen(QPen(i == 2 ? QColor("#52616A") : GRID, 1));
        p->drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
    }
    QFont font = p->font();
    font.setPixelSize(10);
    p->setFont(font);
    p->setPen(LABEL);
    for (int i = 0; i <= 2; ++i) {
        const qreal y = plot.top() + plot.height() * i / 2;
        p->drawText(QRectF(0, y - 7, 29, 14), Qt::AlignRight | Qt::AlignVCenter, QString::number(1 - i));
    }
    p->drawText(QRectF(plot.left(), plot.bottom() + 3, plot.width(), 18), Qt::AlignRight,
                QString::number(ms, 'g', 4) + " ms");
    const auto& wave = m_model->analysis().wave;
    if (wave.empty()) {
        return;
    }
    QPainterPath path;
    const int pixels = std::max(1, int(plot.width()));
    for (int x = 0; x < pixels; ++x) {
        const size_t first = size_t(x) * wave.size() / pixels;
        const size_t last = std::min(wave.size(), std::max(first + 1, size_t(x + 1) * wave.size() / pixels));
        auto bounds = std::minmax_element(wave.begin() + first, wave.begin() + last);
        const auto y = [&](float v) {
            return plot.center().y() - std::clamp(v * gain, -1.0, 1.0) * plot.height() / 2;
        };
        const qreal px = plot.left() + x;
        if (x == 0) {
            path.moveTo(px, y(*bounds.first));
        } else {
            path.lineTo(px, y(*bounds.first));
        }
        path.lineTo(px, y(*bounds.second));
    }
    p->save();
    p->setClipRect(plot);
    p->setPen(QPen(QColor(73, 217, 255, 45), 4));
    p->drawPath(path);
    p->setPen(QPen(QColor("#49D9FF"), 1.2));
    p->drawPath(path);
    p->restore();
}

void FermataPlot::paintSpectrum(QPainter* p)
{
    const auto& a = m_model->analysis();
    const bool log = m_model->setting("logFrequency").toBool();
    const bool linear = m_model->setting("linearAmplitude").toBool();
    const int selectedMax = m_model->setting("frequencyRange").toInt();
    const double nyquist = a.sampleRate > 0 ? a.sampleRate / 2 : 24000.0;
    const double maxHz = selectedMax ? std::min<double>(selectedMax, nyquist) : nyquist;
    const double minHz = log ? 20.0 : 0.0;
    const bool showPitch = m_model->setting("fundamental").toBool();
    const QRectF plot = boundingRect().adjusted(38, 12, -10, showPitch ? -46 : -24);
    if (plot.width() < 8 || plot.height() < 8) {
        return;
    }
    auto xAt = [&](double hz) {
        const double t = log ? std::log(std::max(minHz, hz) / minHz) / std::log(maxHz / minHz)
                             : hz / maxHz;
        return plot.left() + t * plot.width();
    };
    auto yAt = [&](double db) {
        const double t = linear ? std::pow(10.0, std::max(-90.0, db) / 20.0)
                                : (std::clamp(db, -90.0, 0.0) + 90.0) / 90.0;
        return plot.bottom() - std::clamp(t, 0.0, 1.0) * plot.height();
    };
    QFont font = p->font();
    font.setPixelSize(10);
    p->setFont(font);
    for (int i = 0; i <= 3; ++i) {
        const qreal y = plot.top() + plot.height() * i / 3;
        p->setPen(QPen(GRID, 1));
        p->drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
        p->setPen(LABEL);
        const QString label = linear ? QString::number(1.0 - i / 3.0, 'f', 1)
                                     : QString::number(-90 + (3 - i) * 30);
        p->drawText(QRectF(0, y - 7, 34, 14), Qt::AlignRight | Qt::AlignVCenter, label);
    }
    for (int i = 0; i <= 4; ++i) {
        const double t = i / 4.0;
        const double hz = log ? minHz * std::pow(maxHz / minHz, t) : maxHz * t;
        const qreal x = xAt(hz);
        p->setPen(QPen(GRID, 1));
        p->drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
        p->setPen(LABEL);
        const QString label = hz >= 1000 ? QString::number(hz / 1000, 'g', 3) + "k" : QString::number(int(hz));
        p->drawText(QRectF(x - 18, plot.bottom() + 2, 36, 16), Qt::AlignCenter, label);
    }
    if (!a.spectrum.empty() && a.fftSize > 0) {
        auto curve = [&](const std::vector<float>& bins) {
            QPainterPath path;
            const int pixels = std::max(2, int(plot.width()));
            for (int i = 0; i <= pixels; ++i) {
                const double t = double(i) / pixels;
                const double hz = log ? minHz * std::pow(maxHz / minHz, t) : maxHz * t;
                const double nextT = std::min(1.0, double(i + 1) / pixels);
                const double nextHz = log ? minHz * std::pow(maxHz / minHz, nextT) : maxHz * nextT;
                const size_t first = std::clamp(size_t(hz * a.fftSize / a.sampleRate), size_t(1), bins.size() - 1);
                const size_t last = std::min(bins.size() - 1, std::max(first, size_t(nextHz * a.fftSize / a.sampleRate)));
                const float db = *std::max_element(bins.begin() + first, bins.begin() + last + 1);
                const QPointF pt(plot.left() + t * plot.width(), yAt(db));
                if (!i) {
                    path.moveTo(pt);
                } else {
                    path.lineTo(pt);
                }
            }
            return path;
        };
        p->save();
        p->setClipRect(plot);
        QPainterPath line = curve(a.spectrum);
        QPainterPath fill = line;
        fill.lineTo(plot.bottomRight());
        fill.lineTo(plot.bottomLeft());
        fill.closeSubpath();
        QLinearGradient gradient(plot.topLeft(), plot.bottomLeft());
        gradient.setColorAt(0, QColor(255, 145, 184, 90));
        gradient.setColorAt(1, QColor(255, 145, 184, 8));
        p->fillPath(fill, gradient);
        p->setPen(QPen(QColor("#FF91B8"), 1.4));
        p->drawPath(line);
        if (m_model->setting("peakHold").toBool() && !a.peaks.empty()) {
            p->setPen(QPen(QColor("#A66D88"), 1, Qt::DotLine));
            p->drawPath(curve(a.peaks));
        }
        if (showPitch && a.fundamental >= minHz && a.fundamental > 0 && a.fundamental <= maxHz) {
            const bool harmonics = m_model->setting("harmonics").toBool();
            for (int h = 1; h <= (harmonics ? 16 : 1) && h * a.fundamental <= maxHz; ++h) {
                const qreal x = xAt(h * a.fundamental);
                p->setPen(QPen(h == 1 ? QColor("#FFE680") : QColor("#729AA8"), 1, Qt::DashLine));
                p->drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
            }
        }
        p->restore();
    }
    if (showPitch) {
        QString readout = tr("f₀ = —");
        if (a.fundamental > 0) {
            const int midi = int(std::lround(69 + 12 * std::log2(a.fundamental / 440.0)));
            static const char* names[] = { "C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "A♯", "B" };
            const int pc = (midi % 12 + 12) % 12;
            readout = tr("f₀ = %1 Hz   %2%3").arg(a.fundamental, 0, 'f', 2)
                      .arg(names[pc]).arg(int(std::floor(midi / 12.0)) - 1);
        }
        font.setPixelSize(13);
        p->setFont(font);
        p->setPen(QColor("#FFE680"));
        p->drawText(QRectF(8, plot.bottom() + 20, width() - 16, 23), Qt::AlignCenter, readout);
    }
}
