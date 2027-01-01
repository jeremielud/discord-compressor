#include "dropzone.h"
#include "lang.h"

#include <QPainter>

DropZone::DropZone(QWidget *parent)
    : QAbstractButton(parent)
{
    setText(L("Drop videos here", "Dépose tes vidéos ici"));
    setCursor(Qt::PointingHandCursor);
    setMinimumHeight(120);
    setAttribute(Qt::WA_Hover);
}

void DropZone::setHighlighted(bool on)
{
    m_highlighted = on;
    update();
}

// Drawn with the palette, so it follows the light or dark theme of the desktop.
void DropZone::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const bool active = m_highlighted || underMouse() || hasFocus();
    const QColor accent = palette().color(QPalette::Highlight);
    const QColor text = palette().color(QPalette::WindowText);

    QColor fill = m_highlighted ? accent : text;
    fill.setAlphaF(m_highlighted ? 0.18f : 0.04f);
    QColor line = active ? accent : text;
    if (!active)
        line.setAlphaF(0.35f);
    p.setPen(QPen(line, 2, Qt::DashLine));
    p.setBrush(fill);
    p.drawRoundedRect(QRectF(rect()).adjusted(2, 2, -2, -2), 10, 10);

    QFont big = font();
    big.setPointSizeF(big.pointSizeF() * 1.5);
    p.setFont(big);
    p.setPen(text);
    const int middle = height() / 2;
    p.drawText(QRect(0, 0, width(), middle + 4), Qt::AlignHCenter | Qt::AlignBottom, QAbstractButton::text());
    p.setFont(font());
    QColor faded = text;
    faded.setAlphaF(0.7f);
    p.setPen(faded);
    p.drawText(QRect(0, middle + 10, width(), middle - 10), Qt::AlignHCenter | Qt::AlignTop,
               L("or click to choose them", "ou clique pour les choisir"));
}
