#pragma once

#include <QDir>
#include <QString>
#include <QUuid>

// Test-only seam. QTemporaryDir creates its directory with an explicit DACL
// that drops the inheritable ACE the DSH sandbox grants to this process, so
// writes into its children are denied (see docs/DNDL-DECISIONS.md). QDir's
// mkpath keeps the inherited ACL, which is all the tests need from a temporary
// directory: a unique, removable root.
class ScratchDir
{
public:
    ScratchDir()
    {
        path_ = QDir::tempPath() + QStringLiteral("/bugshot_tests-")
                + QUuid::createUuid().toString(QUuid::WithoutBraces);
        valid_ = QDir().mkpath(path_);
    }

    ~ScratchDir()
    {
        if (valid_)
            QDir(path_).removeRecursively();
    }

    ScratchDir(const ScratchDir &) = delete;
    ScratchDir &operator=(const ScratchDir &) = delete;

    bool isValid() const { return valid_; }
    QString path() const { return valid_ ? path_ : QString(); }
    QString filePath(const QString &name) const { return path() + QLatin1Char('/') + name; }

private:
    QString path_;
    bool valid_ = false;
};
