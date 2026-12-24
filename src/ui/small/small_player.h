#pragma once

#include "ui/music.h"
#include "ui/shell/backdrop.h"

#include <QTimer>
#include <QWidget>

namespace olivia::ui {

class SlimBody;
class SmallBody;
class Veil;

/// The small player: a window of its own, without a frame, that stays over the others. When the
/// pointer is elsewhere its controls leave and the desktop may show through it.
class SmallPlayer : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SmallPlayer)

public:
    explicit SmallPlayer(const Music& music, QWidget* parent = nullptr);
    ~SmallPlayer() override;

    /// The cover of what plays, for its ground; none for the plain colour of the page.
    void setCover(const QImage& cover);
    void setEngineReady(bool ready);
    [[nodiscard]] bool isResting() const;
    /// How much shows through now, in percent.
    [[nodiscard]] int clear() const;

Q_SIGNALS:
    void fullWindowAsked();
    /// It was closed; the music goes on.
    void closed();

protected:
    void paintEvent(QPaintEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void closeEvent(QCloseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    bool focusNextPrevChild(bool next) override;

private:
    void makeBody();
    void follow();
    void applyOnTop();
    /// As large as its body; it grows towards the middle of the screen.
    void fit();
    void placeFirst();
    void wake();
    void rest();
    void showClear();

    Music m_music;
    Backdrop m_backdrop;
    Veil* m_veil;
    SmallBody* m_body = nullptr;
    SlimBody* m_slim = nullptr;
    QTimer m_rest;
    bool m_inside = false;
    bool m_engineReady = true;
    bool m_placed = false;
};

} // namespace olivia::ui
