/**
 * SPDX-FileCopyrightText: 2013 Albert Vaca <albertvaka@gmail.com>
 *
 * SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
 */

#include "runcommandplugin.h"

#include <KPluginFactory>

#include <QDBusConnection>
#include <QDir>
#include <QJsonDocument>
#include <QProcess>
#include <QSettings>

#include <KShell>
#include <QEventLoop>
#include <QTimer>

#include <core/daemon.h>
#include <core/device.h>
#include <core/networkpacket.h>
#include <core/openconfig.h>

#include "plugin_runcommand_debug.h"

#define PACKET_TYPE_RUNCOMMAND QStringLiteral("kdeconnect.runcommand")

#ifdef Q_OS_WIN
#define COMMAND "cmd"
#define ARGS "/C"
#else
#define COMMAND "/bin/sh"
#define ARGS "-c"
#endif

K_PLUGIN_CLASS_WITH_JSON(RunCommandPlugin, "kdeconnect_runcommand.json")

RunCommandPlugin::RunCommandPlugin(QObject *parent, const QVariantList &args)
    : KdeConnectPlugin(parent, args)
{
    connect(config(), &KdeConnectPluginConfig::configChanged, this, &RunCommandPlugin::sendConfig);
}

void RunCommandPlugin::receivePacket(const NetworkPacket &np)
{
    if (np.get<bool>(QStringLiteral("requestCommandList"), false)) {
        sendConfig();
        return;
    }

    if (np.has(QStringLiteral("key"))) {
        if (currentProcess) {
            disconnect(currentProcess, &QProcess::readyReadStandardOutput,
                       this, &RunCommandPlugin::onProcessReadyReadState);
            disconnect(currentProcess, &QProcess::finished,
                       this, &RunCommandPlugin::onProcessFinished);
            currentProcess = nullptr;
        }

        QJsonDocument commandsDocument = QJsonDocument::fromJson(config()->getByteArray(QStringLiteral("commands"), "{}"));
        QJsonObject commands = commandsDocument.object();
        QString key = np.get<QString>(QStringLiteral("key"));
        QJsonValue value = commands[key];
        if (value == QJsonValue::Undefined) {
            qCWarning(KDECONNECT_PLUGIN_RUNCOMMAND) << key << "is not a configured command";
        }
        const QJsonObject commandJson = value.toObject();

        qCInfo(KDECONNECT_PLUGIN_RUNCOMMAND) << "Running:" << COMMAND << ARGS << commandJson[QStringLiteral("command")].toString();
        auto *process = new QProcess(this);
        process->setProcessChannelMode(QProcess::MergedChannels);
        process->setReadChannel(QProcess::StandardOutput);

        connect(process, &QProcess::readyReadStandardOutput, this, &RunCommandPlugin::onProcessReadyReadState);
        connect(process, &QProcess::finished, this, &RunCommandPlugin::onProcessFinished);

        connect(process, &QProcess::finished, process, &QObject::deleteLater);
        currentProcess = process;

        process->start(QStringLiteral(COMMAND), QStringList{QStringLiteral(ARGS), commandJson[QStringLiteral("command")].toString()});
    } else if (np.has(QStringLiteral("setup"))) {
        OpenConfig oc;
        oc.openConfiguration(device()->id(), QStringLiteral("kdeconnect_runcommand"));
    } else if (np.has(QStringLiteral("stop"))) {
        if (currentProcess) {
            currentProcess->terminate();
            currentProcess = nullptr;
        }
    }
}

void RunCommandPlugin::onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    qCInfo(KDECONNECT_PLUGIN_RUNCOMMAND) << "Finished with exit code: " << exitCode << " and status " << exitStatus;
    NetworkPacket npOutput(PACKET_TYPE_RUNCOMMAND, {{QStringLiteral("commandFinished"), exitCode != EXIT_FAILURE}});
    sendPacket(npOutput);
    currentProcess = nullptr;
}

void RunCommandPlugin::onProcessReadyReadState()
{
    auto *process = qobject_cast<QProcess*>(sender());
    if (!process) {
        return;
    }

    QTextStream stream(process);
    int extractedLinesCount = 0;
    QString buffer;
    QTextStream extractedLines(&buffer);
    while (!stream.atEnd()) {
        extractedLinesCount++;
        extractedLines << stream.readLine();
        if (extractedLinesCount == 5) {
            sendOutput(extractedLines.readAll());
            extractedLines.flush();
            extractedLinesCount = 0;
        } else {
            extractedLines << "\n";
        }
    }
    if (!buffer.isEmpty()) {
        sendOutput(extractedLines.readAll());
    }
}

void RunCommandPlugin::sendOutput(const QString &output) const
{
    qCInfo(KDECONNECT_PLUGIN_RUNCOMMAND) << "Sending Output: " << output;
    NetworkPacket npOutput(PACKET_TYPE_RUNCOMMAND, {{QStringLiteral("commandOutput"), output}});
    sendPacket(npOutput);
}

void RunCommandPlugin::connected()
{
    sendConfig();
}

void RunCommandPlugin::sendConfig()
{
    QString commands = config()->getString(QStringLiteral("commands"), QStringLiteral("{}"));
    NetworkPacket np(PACKET_TYPE_RUNCOMMAND, {{QStringLiteral("commandList"), commands}});
    np.set<bool>(QStringLiteral("canAddCommand"), true);

    sendPacket(np);
}

#include "moc_runcommandplugin.cpp"
#include "runcommandplugin.moc"
