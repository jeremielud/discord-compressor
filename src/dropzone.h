#pragma once

#include <QAbstractButton>

// Large button to click or to drop on. The drop itself is handled by the whole window.
class DropZone : public QAbstractButton
{
    Q_OBJECT

public:
    explicit DropZone(QWidget *parent = nullptr);
    void setHighlighted(bool on);
    QSize sizeHint() const override { return {480, 150}; }

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    bool m_highlighted = false;
};
