// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QPointer>
#include <QQuickPaintedItem>
#include <qqmlintegration.h>

#include "fermataviewmodel.h"

namespace mu::appshell {
class FermataPlot : public QQuickPaintedItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(FermataViewModel* model READ model WRITE setModel NOTIFY modelChanged)
    Q_PROPERTY(int kind READ kind WRITE setKind NOTIFY kindChanged)

public:
    explicit FermataPlot(QQuickItem* parent = nullptr);
    FermataViewModel* model() const;
    void setModel(FermataViewModel* model);
    int kind() const { return m_kind; }
    void setKind(int kind);
    void paint(QPainter* painter) override;

signals:
    void modelChanged();
    void kindChanged();

protected:
    void mousePressEvent(QMouseEvent* event) override;

private:
    void paintPiano(QPainter* p);
    void paintWave(QPainter* p);
    void paintSpectrum(QPainter* p);
    QRectF keyRect(int pitch, qreal top, qreal height) const;
    QPointer<FermataViewModel> m_model;
    int m_kind = 0;
};
}
