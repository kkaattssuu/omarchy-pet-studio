#pragma once

#include <QObject>
#include <QUrl>
#include <QVariantMap>

class FilePicker : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    ~FilePicker() override;

    void open(bool directory, const QString &title = {}, const QString &acceptLabel = {});
    bool busy() const { return !requestPath.isEmpty(); }

signals:
    void busyChanged();
    void chosen(const QUrl &url);
    void failed(const QString &reason);

private slots:
    void response(uint result, const QVariantMap &data);

private:
    bool watch(const QString &path);
    void disconnectResponse();
    void finish();

    QString requestPath;
};
