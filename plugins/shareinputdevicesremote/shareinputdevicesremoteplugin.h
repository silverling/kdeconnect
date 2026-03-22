/**
 * SPDX-FileCopyrightText: 2024 David Redondo <kde@david-redondo.de>
 * SPDX-FileCopyrightText: 2026 Youssef Al-Bor3y <youssefelbor3y@protonmail.com>
 *
 * SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
 */

#pragma once

#include <QLine>
#include <QObject>
#include <QPointF>
#include <QScreen>

#include <QGuiApplication>
#include <core/kdeconnectplugin.h>

class InputCaptureSession;

class ShareInputDevicesRemotePlugin : public KdeConnectPlugin
{
    Q_OBJECT
public:
    ShareInputDevicesRemotePlugin(QObject *parent, const QVariantList &args);

    void receivePacket(const NetworkPacket &np) override;
    void connected() override;
    QString dbusPath() const override;

private:
    void resolveExitScreens(const QList<QScreen *> &screens);
    void release(const QPointF &coords);
    enum Edge {
        // Edges are inverted as the remote device sends the edge the cursor exited from,
        // and we should enter from the opposite edge on this side.
        TOP_EDGE = Qt::BottomEdge,
        LEFT_EDGE = Qt::RightEdge,
        RIGHT_EDGE = Qt::LeftEdge,
        BOTTOM_EDGE = Qt::TopEdge
    };
    struct Screen {
        int topBarrier = 0;
        int leftBarrier = 0;
        int rightBarrier = 0;
        int bottomBarrier = 0;

        QPointF topLeft() const
        {
            return {(qreal)leftBarrier, (qreal)topBarrier};
        }
        QPointF topRight() const
        {
            return {(qreal)rightBarrier, (qreal)topBarrier};
        }
        QPointF bottomLeft() const
        {
            return {(qreal)leftBarrier, (qreal)bottomBarrier};
        }
        QPointF bottomRight() const
        {
            return {(qreal)rightBarrier, (qreal)bottomBarrier};
        }

        static Screen fromQScreen(const QScreen *screen)
        {
            return Screen{screen->geometry().y(),
                          screen->geometry().x(),
                          screen->geometry().x() + screen->geometry().width(),
                          screen->geometry().y() + screen->geometry().height()};
        }
    };
    struct Cursor {
        bool doWeHaveIt = false;
        Screen enterScreen;
        Edge enterEdge;
        QPointF enterPosition;
        QPointF currentPosition;
    };
    Cursor m_cursor;
    QMap<QString, Screen> m_exitScreens;
};
