#pragma once
#include "Installations.h"
#include <QProcess>
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>

namespace Ea {
inline bool openClient() {
    QStringList clients;
    for (const auto &view : {QSettings::Registry32Format,QSettings::Registry64Format}) {
        QSettings path("HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\EADesktop.exe",view);
        clients << path.value("Default").toString();
    }
    for (const auto &env : {"ProgramFiles","ProgramFiles(x86)"}) {
        const auto root=qEnvironmentVariable(env);
        if (!root.isEmpty()) clients << root+"/Electronic Arts/EA Desktop/EA Desktop/EADesktop.exe";
    }
    for (const auto &exe : clients) {
        if (QFileInfo(exe).isFile() && QProcess::startDetached(exe,{})) return true;
    }
    return false;
}

inline QJsonObject scan(const QVariantList &folders) {
    QVariantList games;
    QSet<QString> seen;
    for (const auto &folder : folders) {
        QDir root(folder.toMap().value("path").toString());
        if (!root.exists() || !root.isReadable()) { return {{"folderError",root.path()}}; }
        auto dirs = root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable);
        dirs.prepend(QFileInfo(root.path()));
        for (const auto &dir : dirs) {
            QDir gameDir(dir.absoluteFilePath());
            const auto manifest = gameDir.filePath("__Installer/installerdata.xml");
            if (!QFileInfo(manifest).isFile()) continue;
            QFile file(manifest);
            if (!file.open(QIODevice::ReadOnly)) { return {{"fileError",manifest}}; }
            QXmlStreamReader xml(&file);
            QStringList ids;
            QString name;
            while (!xml.atEnd()) {
                xml.readNext();
                if (!xml.isStartElement()) continue;
                if (xml.name() == u"contentID") {
                    const auto id = xml.readElementText().trimmed();
                    if (!id.isEmpty() && !ids.contains(id)) ids.append(id);
                }
                else if (xml.name() == u"gameTitle" && name.isEmpty()) name = xml.readElementText(QXmlStreamReader::IncludeChildElements).trimmed();
            }
            if (xml.hasError()) { return {{"fileError",manifest}}; }
            const QString id = ids.join(',');
            if (!id.isEmpty() && !seen.contains(id)) {
                seen.insert(id);
                games.append(QVariantMap{{"app_id", id}, {"name", name.isEmpty() ? dir.fileName() : name}, {"installed_path", dir.absoluteFilePath()}});
            }
        }
    }
    QJsonObject installed;
    for (const auto &item:games) {
        const auto game=item.toMap();
        installed[game["app_id"].toString()]=QJsonObject{{"path",game["installed_path"].toString()}};
    }
    return {{"installed",installed},{"games",QJsonArray::fromVariantList(games)}};
}
}
