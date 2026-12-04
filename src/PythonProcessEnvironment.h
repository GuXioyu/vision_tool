#pragma once

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QString>

inline QString pythonWorkerExecutable()
{
    const QString bundled = QCoreApplication::applicationDirPath()
                            + QStringLiteral("/python_worker/python.exe");
    return QFileInfo(bundled).isFile() ? bundled : QStringLiteral(OCR_PYTHON_EXECUTABLE);
}

inline QProcessEnvironment pythonProcessEnvironment()
{
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    const QString packageDirectory =
        QCoreApplication::applicationDirPath() + QStringLiteral("/python_packages");
    const QString existingPythonPath = environment.value(QStringLiteral("PYTHONPATH"));
    const QString pythonPath = existingPythonPath.isEmpty()
                                   ? packageDirectory
                                   : packageDirectory + QDir::listSeparator() + existingPythonPath;
    environment.insert(QStringLiteral("PYTHONPATH"), pythonPath);
    return environment;
}
