#pragma once

#include "Placer.hpp"
#include "Logger.hpp"

#include <QWidget>
#include <QWheelEvent>
#include <QSet>

class ViewPlacement : public QWidget {
    Q_OBJECT
public:
    explicit ViewPlacement(QWidget* parent = nullptr);

    void setPlacement(const PlacementResult& result, const DesignData& design,
        const QVector<NetsData>& nets, const DecoderParams& params);
    void clear();

protected:
    void paintEvent(QPaintEvent* e) override;
    void wheelEvent(QWheelEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;

private:
    struct TraceSegment {
        QPoint start;
        QPoint end;
        QString netId;
    };

    QVector<TraceSegment> traces;
    QSet<QString> routedNets;

    bool isRoutingMode = false;
    QString routingNetId;
    QPoint lastPoint;
    QPoint currentMouseWorldPos;

    PlacementResult placement;
    DesignData designView;
    DecoderParams paramsData;
    QVector<NetsData> netsView;
    bool hasData = false;

    bool showNets = true;
    QHash<QString, int> idToIndex;

    double scale = 1.0;
    QPointF offset;
    QRectF viewport;

    bool dragging = false;
    QPoint lastPos;

    QString selectedBlockId;
    QSet<QString> connectedBlockIds;

    QPointF worldToScreen(double x, double y) const;
    void fitToView();

    QPoint snapToGrid(const QPoint& worldPos) const;

    int blockAt(const QPoint& screenPos) const;
    int traceAt(const QPoint& screenPos) const;
    int portAt(const QPoint& screenPos) const; // Поиск порта под курсором

    void updateConnectedBlocks();

    bool isPointBlocked(const QPoint& p, const QVector<QString>& ignoreBlocks) const;

    QColor blockColor(const QString& id, bool rotated) const;
    QColor netColor(const NetsData& net) const;
    bool isNetSelected(const NetsData& net) const;

    // Проверка препятствий (теперь проверяет и трассы, и блоки)
    bool isSegmentBlocked(const QPoint& p1, const QPoint& p2, const QVector<QString>& ignoreBlocks) const;
    void finishRouting();
    void cancelRouting();

public slots:
    void startRouting();
    void setShowNets(bool on);
    void clearSelection();
};