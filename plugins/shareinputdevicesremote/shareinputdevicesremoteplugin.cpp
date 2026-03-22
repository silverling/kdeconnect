/**
 * SPDX-FileCopyrightText: 2024 David Redondo <kde@david-redondo.de>
 * SPDX-FileCopyrightText: 2026 Youssef Al-Bor3y <youssefelbor3y@protonmail.com>
 *
 * SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
 */
#include "shareinputdevicesremoteplugin.h"
#include "networkpacket.h"

#include <core/daemon.h>
#include <core/device.h>

#include <KPluginFactory>

#include <QDBusConnection>
#include <QGuiApplication>
#include <QPointF>
#include <QScreen>

using namespace Qt::StringLiterals;

#define PACKET_TYPE_MOUSEPAD_REQUEST u"kdeconnect.mousepad.request"_s
#define PACKET_TYPE_SHAREINPUTDEVICES u"kdeconnect.shareinputdevices"_s
#define PACKET_TYPE_SHAREINPUTDEVICES_REQUEST u"kdeconnect.shareinputdevices.request"_s

K_PLUGIN_CLASS_WITH_JSON(ShareInputDevicesRemotePlugin, "kdeconnect_shareinputdevicesremote.json")

ShareInputDevicesRemotePlugin::ShareInputDevicesRemotePlugin(QObject *parent, const QVariantList &args)
    : KdeConnectPlugin(parent, args)
    , m_cursor()
{
}

void ShareInputDevicesRemotePlugin::connected()
{
    resolveExitScreens(QGuiApplication::screens());
    connect(qGuiApp, &QGuiApplication::screenAdded, this, [this](QScreen *screen) {
        resolveExitScreens({screen});
    });
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, [this]() {
        resolveExitScreens(QGuiApplication::screens());
    });
}

void ShareInputDevicesRemotePlugin::receivePacket(const NetworkPacket &np)
{
    if (np.type() == PACKET_TYPE_SHAREINPUTDEVICES_REQUEST) {
        KdeConnectPlugin *mousePadPlugin = device()->plugin(u"kdeconnect_mousepad"_s);

        if (m_exitScreens.empty() || !mousePadPlugin) {
            release({np.get<double>(u"deltax"_s, m_cursor.enterPosition.x()), np.get<double>(u"deltay"_s, m_cursor.enterPosition.y())});
            return;
        }

        m_cursor.enterEdge = np.get<Edge>(u"exitEdge"_s);
        const QPointF delta = {np.get<double>(u"deltax"_s), np.get<double>(u"deltay"_s)};

        switch (m_cursor.enterEdge) {
        case TOP_EDGE:
            m_cursor.enterScreen = m_exitScreens.value(u"top"_s);
            m_cursor.enterPosition = m_cursor.enterScreen.topLeft() + delta;
            break;
        case LEFT_EDGE:
            m_cursor.enterScreen = m_exitScreens.value(u"left"_s);
            m_cursor.enterPosition = m_cursor.enterScreen.topLeft() + delta;
            break;
        case RIGHT_EDGE:
            m_cursor.enterScreen = m_exitScreens.value(u"right"_s);
            m_cursor.enterPosition = m_cursor.enterScreen.topRight() + delta;
            break;
        case BOTTOM_EDGE:
            m_cursor.enterScreen = m_exitScreens.value(u"bottom"_s);
            m_cursor.enterPosition = m_cursor.enterScreen.bottomLeft() + delta;
            break;
        }
        m_cursor.currentPosition = m_cursor.enterPosition;
        m_cursor.doWeHaveIt = true;

        NetworkPacket packet(PACKET_TYPE_MOUSEPAD_REQUEST, {{u"x"_s, m_cursor.enterPosition.x()}, {u"y"_s, m_cursor.enterPosition.y()}});
        mousePadPlugin->receivePacket(packet);
    }

    if (np.type() == PACKET_TYPE_MOUSEPAD_REQUEST && np.has(u"dx"_s) && m_cursor.doWeHaveIt) {
        m_cursor.currentPosition += {np.get<double>(u"dx"_s), np.get<double>(u"dy"_s)};

        switch (m_cursor.enterEdge) {
        case TOP_EDGE:
            if (m_cursor.currentPosition.y() < m_cursor.enterScreen.topBarrier) {
                release(m_cursor.currentPosition - m_cursor.enterScreen.topLeft());
            }
            break;
        case LEFT_EDGE:
            if (m_cursor.currentPosition.x() < m_cursor.enterScreen.leftBarrier) {
                release(m_cursor.currentPosition - m_cursor.enterScreen.topLeft());
            }
            break;
        case RIGHT_EDGE:
            if (m_cursor.currentPosition.x() > m_cursor.enterScreen.rightBarrier) {
                release(m_cursor.currentPosition - m_cursor.enterScreen.topRight());
            }
            break;
        case BOTTOM_EDGE:
            if (m_cursor.currentPosition.y() > m_cursor.enterScreen.bottomBarrier) {
                release(m_cursor.currentPosition - m_cursor.enterScreen.bottomLeft());
            }
            break;
        }
    }
}

void ShareInputDevicesRemotePlugin::resolveExitScreens(const QList<QScreen *> &screens)
{
    for (const QScreen *QScreenObj : screens) {
        const Screen screen = Screen::fromQScreen(QScreenObj);

        if (!m_exitScreens.contains(u"top"_s) || screen.topBarrier < m_exitScreens[u"top"_s].topBarrier)
            m_exitScreens[u"top"_s] = screen;
        if (!m_exitScreens.contains(u"left"_s) || screen.leftBarrier < m_exitScreens[u"left"_s].leftBarrier)
            m_exitScreens[u"left"_s] = screen;
        if (!m_exitScreens.contains(u"right"_s) || screen.rightBarrier > m_exitScreens[u"right"_s].rightBarrier)
            m_exitScreens[u"right"_s] = screen;
        if (!m_exitScreens.contains(u"bottom"_s) || screen.bottomBarrier > m_exitScreens[u"bottom"_s].bottomBarrier)
            m_exitScreens[u"bottom"_s] = screen;
    }
}

void ShareInputDevicesRemotePlugin::release(const QPointF &coords)
{
    NetworkPacket packet(PACKET_TYPE_SHAREINPUTDEVICES, {{u"releaseDeltax"_s, coords.x()}, {u"releaseDeltay"_s, coords.y()}});
    sendPacket(packet);
    m_cursor.doWeHaveIt = false;
}

QString ShareInputDevicesRemotePlugin::dbusPath() const
{
    return QLatin1String("/modules/kdeconnect/devices/%1/shareinputdevicesremote").arg(device()->id());
}

#include "shareinputdevicesremoteplugin.moc"
