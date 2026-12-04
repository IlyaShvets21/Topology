#include "ViewPlacement.hpp"

#include <QPainter>
#include <QVBoxLayout>
#include <QGraphicsView>
#include <QCursor>
#include <QMouseEvent>
#include <algorithm>

ViewPlacement::ViewPlacement(QWidget* parent) : QWidget(parent) {
    setMinimumSize(300, 200);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setAutoFillBackground(true);
    setMouseTracking(true);

    QPalette pal = palette();
    pal.setColor(QPalette::Window, QColor(30, 30, 30));
    setPalette(pal);
}

void ViewPlacement::setShowNets(bool on) {
    showNets = on;
    update();
}

void ViewPlacement::fitToView() {
    if (!hasData) return;
    QRectF bbox(0, 0, designView.chipWidth, designView.chipHeight);
    const int margin = 20;
    const double availW = width() - 2 * margin;
    const double availH = height() - 2 * margin;
    if (availW <= 0 || availH <= 0) return;

    const double sx = availW / bbox.width();
    const double sy = availH / bbox.height();
    scale = std::min(sx, sy);

    offset = QPointF(margin + (availW - bbox.width() * scale) / 2.0 - bbox.x() * scale,
        margin + (availH - bbox.height() * scale) / 2.0 - bbox.y() * scale);
}

int ViewPlacement::blockAt(const QPoint& screenPos) const {
    if (!hasData) return -1;
    const double worldX = (screenPos.x() - offset.x()) / scale;
    const double worldY = designView.chipHeight - (screenPos.y() - offset.y()) / scale;

    for (int i = 0; i < placement.blocks.size(); ++i) {
        const auto& b = placement.blocks[i];
        if (worldX >= b.x && worldX <= b.x + b.width &&
            worldY >= b.y && worldY <= b.y + b.height) {
            return i;
        }
    }
    return -1;
}

int ViewPlacement::traceAt(const QPoint& screenPos) const {
    const double worldX = (screenPos.x() - offset.x()) / scale;
    const double worldY = designView.chipHeight - (screenPos.y() - offset.y()) / scale;
    QPoint p(worldX, worldY);

    for (int i = 0; i < traces.size(); ++i) {
        const auto& t = traces[i];
        int minX = std::min(t.start.x(), t.end.x());
        int maxX = std::max(t.start.x(), t.end.x());
        int minY = std::min(t.start.y(), t.end.y());
        int maxY = std::max(t.start.y(), t.end.y());
        int tol = (int)(5 / scale);

        if (p.x() >= minX - tol && p.x() <= maxX + tol &&
            p.y() >= minY - tol && p.y() <= maxY + tol) {
            return i;
        }
    }
    return -1;
}

void ViewPlacement::updateConnectedBlocks() {
    connectedBlockIds.clear();
    if (selectedBlockId.isEmpty()) return;
    for (const NetsData& net : netsView) {
        if (net.block_ids.contains(selectedBlockId)) {
            for (const QString& id : net.block_ids) {
                if (id != selectedBlockId) connectedBlockIds.insert(id);
            }
        }
    }
}

QColor ViewPlacement::blockColor(const QString& id, bool rotated) const {
    if (selectedBlockId.isEmpty()) return rotated ? QColor(0, 255, 0) : QColor(0, 0, 255);
    if (id == selectedBlockId) return QColor(255, 255, 0);
    if (connectedBlockIds.contains(id)) return QColor(255, 165, 0);
    return QColor(80, 80, 80);
}

QColor ViewPlacement::netColor(const NetsData& net) const {
    if (selectedBlockId.isEmpty()) return QColor(255, 0, 0);
    if (isNetSelected(net)) return QColor(255, 100, 0);
    return QColor(80, 80, 80);
}

bool ViewPlacement::isNetSelected(const NetsData& net) const {
    if (selectedBlockId.isEmpty()) return false;
    return net.block_ids.contains(selectedBlockId);
}

void ViewPlacement::clearSelection() {
    selectedBlockId.clear();
    connectedBlockIds.clear();
    isRoutingMode = false;
    update();
}

void ViewPlacement::setPlacement(const PlacementResult& result, const DesignData& design,
    const QVector<NetsData>& nets, const DecoderParams& params) {
    placement = result;
    designView = design;
    paramsData = params;
    netsView = nets;
    hasData = true;

    idToIndex.clear();
    for (int i = 0; i < placement.blocks.size(); ++i) {
        idToIndex[placement.blocks[i].id] = i;
    }
    fitToView();
    update();
}

void ViewPlacement::clear() {
    hasData = false;
    traces.clear();
    routedNets.clear();
    update();
}

QPointF ViewPlacement::worldToScreen(double x, double y) const {
    return QPointF(offset.x() + x * scale, offset.y() + y * scale);
}

bool ViewPlacement::isPointBlocked(const QPoint& p, const QVector<QString>& ignoreBlocks) const {
    if (p.x() < 0 || p.y() < 0 || p.x() > designView.chipWidth || p.y() > designView.chipHeight) return true;
    for (const auto& b : placement.blocks) {
        if (ignoreBlocks.contains(b.id)) continue;
        if (p.x() >= b.x && p.x() <= b.x + b.width && p.y() >= b.y && p.y() <= b.y + b.height) return true;
    }
    return false;
}

bool ViewPlacement::isSegmentBlocked(const QPoint& p1, const QPoint& p2, const QVector<QString>& ignoreBlocks) const {
    if (p1.x() < 0 || p1.y() < 0 || p1.x() > designView.chipWidth || p1.y() > designView.chipHeight ||
        p2.x() < 0 || p2.y() < 0 || p2.x() > designView.chipWidth || p2.y() > designView.chipHeight) {
        return true;
    }

    for (const auto& b : placement.blocks) {
        if (ignoreBlocks.contains(b.id)) continue;
        if (p1.y() == p2.y()) {
            int minX = std::min(p1.x(), p2.x()), maxX = std::max(p1.x(), p2.x());
            if (p1.y() > b.y && p1.y() < b.y + b.height && maxX > b.x && minX < b.x + b.width) return true;
        }
        else if (p1.x() == p2.x()) {
            int minY = std::min(p1.y(), p2.y()), maxY = std::max(p1.y(), p2.y());
            if (p1.x() > b.x && p1.x() < b.x + b.width && maxY > b.y && minY < b.y + b.height) return true;
        }
    }

    for (const auto& trace : traces) {
        if (trace.netId == routingNetId) continue;

        if (p1.y() == p2.y() && trace.start.y() == trace.end.y()) {
            if (p1.y() == trace.start.y()) {
                int minX1 = std::min(p1.x(), p2.x()), maxX1 = std::max(p1.x(), p2.x());
                int minX2 = std::min(trace.start.x(), trace.end.x()), maxX2 = std::max(trace.start.x(), trace.end.x());
                if (maxX1 > minX2 && minX1 < maxX2) return true;
            }
        }
        else if (p1.x() == p2.x() && trace.start.x() == trace.end.x()) {
            if (p1.x() == trace.start.x()) {
                int minY1 = std::min(p1.y(), p2.y()), maxY1 = std::max(p1.y(), p2.y());
                int minY2 = std::min(trace.start.y(), trace.end.y()), maxY2 = std::max(trace.start.y(), trace.end.y());
                if (maxY1 > minY2 && minY1 < maxY2) return true;
            }
        }
        else if (p1.y() == p2.y() && trace.start.x() == trace.end.x()) {
            int minX = std::min(p1.x(), p2.x()), maxX = std::max(p1.x(), p2.x());
            int minY = std::min(trace.start.y(), trace.end.y()), maxY = std::max(trace.start.y(), trace.end.y());
            if (trace.start.x() >= minX && trace.start.x() <= maxX &&
                p1.y() >= minY && p1.y() <= maxY) {
                return true;
            }
        }
        else if (p1.x() == p2.x() && trace.start.y() == trace.end.y()) {
            int minY = std::min(p1.y(), p2.y()), maxY = std::max(p1.y(), p2.y());
            int minX = std::min(trace.start.x(), trace.end.x()), maxX = std::max(trace.start.x(), trace.end.x());
            if (trace.start.y() >= minY && trace.start.y() <= maxY &&
                p1.x() >= minX && p1.x() <= maxX) {
                return true;
            }
        }
    }
    return false;
}

void ViewPlacement::startRouting() {
    if (selectedBlockId.isEmpty()) return;
    for (const NetsData& net : netsView) {
        if (net.block_ids.contains(selectedBlockId) && !routedNets.contains(net.net_id)) {
            routingNetId = net.net_id;
            isRoutingMode = true;
            const auto it = idToIndex.find(selectedBlockId);
            if (it != idToIndex.end()) {
                const auto& b = placement.blocks[it.value()];
                lastPoint = QPoint(b.x + b.width / 2, b.y + b.height / 2); // Старт из центра
                currentMouseWorldPos = lastPoint;
            }
            update();
            return;
        }
    }
}

QPoint ViewPlacement::snapToGrid(const QPoint& worldPos) const {
    int g = designView.gridSize > 0 ? designView.gridSize : 10;
    return QPoint(
        qRound((double)worldPos.x() / g) * g,
        qRound((double)worldPos.y() / g) * g
    );
}

void ViewPlacement::finishRouting() {
    if (isRoutingMode) {
        isRoutingMode = false;
        routedNets.insert(routingNetId);
        routingNetId.clear();
        selectedBlockId.clear();
        update();
    }
}

void ViewPlacement::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), QColor(30, 30, 30));

    if (!hasData) {
        p.setPen(QColor(150, 150, 150));
        p.drawText(rect(), Qt::AlignCenter, tr("No placement yet. \nRun and press View."));
        return;
    }

    const int margin = 20;
    viewport = rect().adjusted(margin, margin, -margin, -margin);

    const double chipW = std::max(1, designView.chipWidth);
    const double chipH = std::max(1, designView.chipHeight);
    const double drawW = chipW * scale;
    const double drawH = chipH * scale;

    const int gridSize = designView.gridSize > 0 ? designView.gridSize : 10;
    p.setPen(QPen(QColor(60, 60, 60), 1));
    for (int gx = 0; gx <= designView.chipWidth; gx += gridSize) {
        const double sxPos = worldToScreen(gx, 0).x();
        p.drawLine(QPointF(sxPos, offset.y()), QPointF(sxPos, offset.y() + drawH));
    }
    for (int gy = 0; gy <= designView.chipHeight; gy += gridSize) {
        const double syPos = worldToScreen(0, designView.chipHeight - gy).y();
        p.drawLine(QPointF(offset.x(), syPos), QPointF(offset.x() + drawW, syPos));
    }

    if (paramsData.useTracing) {
        const int step = designView.lineSize + designView.channelSize;
        p.setPen(QPen(QColor(255, 0, 0), 1));
        for (int y = 0; y <= designView.chipHeight; y += step) {
            const double syPos = worldToScreen(0, designView.chipHeight - y).y();
            p.drawLine(QPointF(offset.x(), syPos), QPointF(offset.x() + drawW, syPos));
        }
        if (designView.channelSize > 0) {
            for (int y = designView.lineSize; y <= designView.chipHeight; y += step) {
                const double syPos = worldToScreen(0, designView.chipHeight - y).y();
                p.drawLine(QPointF(offset.x(), syPos), QPointF(offset.x() + drawW, syPos));
            }
        }
    }

    p.setPen(QPen(QColor(200, 200, 200), 2));
    p.drawRect(QRectF(offset, QSizeF(drawW, drawH)));

    QFont small = font();
    small.setPointSize(8);
    p.setFont(small);
    for (const auto& b : placement.blocks) {
        const QPointF tl = worldToScreen(b.x, designView.chipHeight - b.y - b.height);
        const QRectF r(tl.x(), tl.y(), b.width * scale, b.height * scale);
        p.setBrush(blockColor(b.id, b.rotate));
        p.setPen(QPen(QColor(20, 20, 20), 1));
        p.drawRect(r);

        if (r.width() > 20 && r.height() > 12) {
            p.setPen((b.id == selectedBlockId || connectedBlockIds.contains(b.id)) ? Qt::black : Qt::white);
            p.drawText(r, Qt::AlignCenter, b.id);
        }

        if (isRoutingMode && connectedBlockIds.contains(b.id) && b.id != selectedBlockId) {
            QPointF center = worldToScreen(b.x + b.width / 2, designView.chipHeight - (b.y + b.height / 2));
            p.setPen(QPen(QColor(255, 100, 0), 1, Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(center, 6 * scale, 6 * scale);
        }
    }

    p.setBrush(Qt::NoBrush);
    if (showNets) {
        for (const NetsData& net : netsView) {
            if (routedNets.contains(net.net_id)) continue; 
            const int k = net.block_ids.size();
            if (k < 2) continue;

            QVector<QPointF> centers;
            for (const QString& id : net.block_ids) {
                const auto it = idToIndex.find(id);
                if (it != idToIndex.end()) {
                    const auto& b = placement.blocks[it.value()];
                    centers.push_back(worldToScreen(b.x + b.width * 0.5, designView.chipHeight - (b.y + b.height * 0.5)));
                }
            }
            if (centers.size() < 2) continue;

            p.setPen(QPen(netColor(net), isNetSelected(net) ? 2.0 : 1.0));
            for (int a = 0; a < centers.size(); ++a)
                for (int b = a + 1; b < centers.size(); ++b)
                    p.drawLine(centers[a], centers[b]);
        }
    }

    p.setPen(QPen(QColor(0, 255, 0), 2, Qt::SolidLine));
    for (const auto& trace : traces) {
        QPointF p1 = worldToScreen(trace.start.x(), designView.chipHeight - trace.start.y());
        QPointF p2 = worldToScreen(trace.end.x(), designView.chipHeight - trace.end.y());
        p.drawLine(p1, p2);
    }

    if (isRoutingMode) {
        QPointF lastP = worldToScreen(lastPoint.x(), designView.chipHeight - lastPoint.y());
        QPointF mouseP = worldToScreen(currentMouseWorldPos.x(), designView.chipHeight - currentMouseWorldPos.y());

        QPointF midP = QPointF(mouseP.x(), lastP.y()); 

        const NetsData* net = nullptr;
        for (const NetsData& n : netsView) {
            if (n.net_id == routingNetId) { net = &n; break; }
        }

        if (net) {
            bool b1 = isSegmentBlocked(lastPoint, QPoint(currentMouseWorldPos.x(), lastPoint.y()), net->block_ids);
            bool b2 = isSegmentBlocked(QPoint(currentMouseWorldPos.x(), lastPoint.y()), currentMouseWorldPos, net->block_ids);

            if (b1 && !b2) {
                midP = QPointF(lastP.x(), mouseP.y());
                std::swap(b1, b2); 
                b1 = isSegmentBlocked(lastPoint, QPoint(lastPoint.x(), currentMouseWorldPos.y()), net->block_ids);
                b2 = isSegmentBlocked(QPoint(lastPoint.x(), currentMouseWorldPos.y()), currentMouseWorldPos, net->block_ids);
            }

            p.setPen(QPen((b1 || b2) ? QColor(255, 0, 0) : QColor(0, 200, 0), 1, Qt::DashLine));
            p.drawLine(lastP, midP);
            p.drawLine(midP, mouseP);
        }
    }

    // Инфо
    p.setPen(QColor(180, 180, 180));
    p.setFont(font());
    p.drawText(QRectF(0, 0, width(), margin), Qt::AlignLeft | Qt::AlignVCenter,
        QString("Chip: %1 x %2 | Area: %3 | HPWL: %4")
        .arg(designView.chipWidth).arg(designView.chipHeight)
        .arg(placement.area).arg(QString::number(placement.hpwl, 'f', 2)));
}

void ViewPlacement::wheelEvent(QWheelEvent* e) {
    if (!hasData) return;
    const QPointF cursor = e->posF();
    const QPointF worldBefore((cursor.x() - offset.x()) / scale, (cursor.y() - offset.y()) / scale);
    const double factor = (e->angleDelta().y() > 0) ? 1.15 : 1.0 / 1.15;
    scale = std::max(0.05, std::min(scale * factor, 50.0));
    offset = QPointF(cursor.x() - worldBefore.x() * scale, cursor.y() - worldBefore.y() * scale);
    update();
}

void ViewPlacement::mousePressEvent(QMouseEvent* e) {
    if (e->button() == Qt::MiddleButton || (e->button() == Qt::LeftButton && (e->modifiers() & Qt::ControlModifier))) {
        dragging = true;
        lastPos = e->pos();
        setCursor(Qt::ClosedHandCursor);
        return;
    }

    if (isRoutingMode) {
        const double wx = (e->pos().x() - offset.x()) / scale;
        const double wy = designView.chipHeight - (e->pos().y() - offset.y()) / scale;
        QPoint p = snapToGrid(QPoint(wx, wy)); // ← Привязка к сетке

        if (e->button() == Qt::LeftButton) {
            const NetsData* net = nullptr;
            for (const NetsData& n : netsView) {
                if (n.net_id == routingNetId) { net = &n; break; }
            }
            if (!net) return;

            for (const QString& targetId : net->block_ids) {
                if (targetId == selectedBlockId) continue;

                const auto it = idToIndex.find(targetId);
                if (it == idToIndex.end()) continue;

                const auto& b = placement.blocks[it.value()];
                QPoint center = snapToGrid(QPoint(b.x + b.width / 2, b.y + b.height / 2));

                if (std::abs(p.x() - center.x()) < designView.gridSize / 2 &&
                    std::abs(p.y() - center.y()) < designView.gridSize / 2) {
                    QPoint centerSnapped = snapToGrid(center);

                    if (lastPoint.x() != centerSnapped.x()) {
                        traces.push_back({ lastPoint, QPoint(centerSnapped.x(), lastPoint.y()), routingNetId });
                    }
                    if (lastPoint.y() != centerSnapped.y()) {
                        QPoint start = (lastPoint.x() != centerSnapped.x())
                            ? QPoint(centerSnapped.x(), lastPoint.y())
                            : lastPoint;
                        traces.push_back({ start, centerSnapped, routingNetId });
                    }

                    lastPoint = centerSnapped;

                    finishRouting();
                    update();  
                    return;
                }
            }

            bool blocked1 = isSegmentBlocked(lastPoint, QPoint(p.x(), lastPoint.y()), net->block_ids);
            bool blocked2 = isSegmentBlocked(QPoint(p.x(), lastPoint.y()), p, net->block_ids);

            if (blocked1 || blocked2) {
                Logger::instance().log("Cannot place point: segment blocked.");
                return;
            }

            if (lastPoint.x() != p.x()) {
                traces.push_back({ lastPoint, QPoint(p.x(), lastPoint.y()), routingNetId });
            }
            if (lastPoint.y() != p.y()) {
                QPoint start = (lastPoint.x() != p.x()) ? QPoint(p.x(), lastPoint.y()) : lastPoint;
                traces.push_back({ start, p, routingNetId });
            }
            lastPoint = p;
            update();
            return;
        }
        else if (e->button() == Qt::RightButton) {
            int tIdx = traceAt(e->pos());
            if (tIdx >= 0) {
                QString netId = traces[tIdx].netId;
                traces.remove(tIdx);
                routedNets.remove(netId);
                update();
            }
            else {
                finishRouting();
            }
            return;
        }
    }

    if (e->button() == Qt::LeftButton && hasData) {
        const int idx = blockAt(e->pos());
        if (idx >= 0) {
            const QString& id = placement.blocks[idx].id;
            if (id == selectedBlockId) {
                selectedBlockId.clear();
                connectedBlockIds.clear();
            }
            else {
                selectedBlockId = id;
                updateConnectedBlocks();
            }
            update();
        }
        else {
            if (!selectedBlockId.isEmpty()) {
                selectedBlockId.clear();
                connectedBlockIds.clear();
                update();
            }
        }
    }
}


void ViewPlacement::mouseMoveEvent(QMouseEvent* e) {
    if (dragging) {
        const QPoint delta = e->pos() - lastPos;
        lastPos = e->pos();
        offset += delta;
        update();
        return;
    }

    if (isRoutingMode) {
        const double wx = (e->pos().x() - offset.x()) / scale;
        const double wy = designView.chipHeight - (e->pos().y() - offset.y()) / scale;
        currentMouseWorldPos = snapToGrid(QPoint(wx, wy)); // ← Привязка к сетке
        update();
    }
}

void ViewPlacement::mouseReleaseEvent(QMouseEvent* e) {
    if (dragging) {
        dragging = false;
        setCursor(Qt::ArrowCursor);
        return;
    }
    QWidget::mouseReleaseEvent(e);
}