#pragma once
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QVariantList>
#include <QRegularExpression>
#include <QXmlStreamReader>

namespace Ea {
inline bool validOffer(const QString &id) {
    static const QRegularExpression re(R"(\A[A-Za-z0-9_.:-]+(,[A-Za-z0-9_.:-]+)*\z)");
    return re.match(id).hasMatch();
}

inline QStringList roots() {
    QStringList paths;
    for (const auto &env : {"ProgramFiles", "ProgramFiles(x86)"}) {
        const auto base=qEnvironmentVariable(env);
        if (!base.isEmpty()) paths.append(base+"/EA Games");
    }
    for (const auto &view : {QSettings::Registry32Format,QSettings::Registry64Format}) {
        QSettings games("HKEY_LOCAL_MACHINE\\SOFTWARE\\EA Games",view);
        for (const auto &game : games.childGroups()) {
            const auto dir=games.value(game+"/Install Dir").toString();
            if (!dir.isEmpty()) paths.append(QFileInfo(dir).absoluteDir().absolutePath());
        }
    }
    return paths;
}

inline QString installedPath(const QString &app,const QVariantList &folders) {
    for (const auto &folder : folders) {
        const QDir root(folder.toMap().value("path").toString());
        auto dirs=root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable);
        dirs.prepend(QFileInfo(root.path()));
        for (const auto &dir : dirs) {
            QFile file(dir.filePath()+"/__Installer/installerdata.xml");
            if (!file.open(QIODevice::ReadOnly)) continue;
            QXmlStreamReader xml(&file);
            while (!xml.atEnd()) {
                xml.readNext();
                if (xml.isStartElement() && (xml.name()==u"offerId" || xml.name()==u"contentID") &&
                    xml.readElementText().trimmed()==app) return dir.absoluteFilePath();
            }
        }
    }
    return {};
}
}
