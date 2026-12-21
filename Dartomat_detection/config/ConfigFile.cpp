#include "config/ConfigFile.h"

#include <cmath>
#include <limits>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStringList>

namespace dartomat::detection {

namespace {

// Reads typed values from one JSON object and collects what's wrong with it.
class ObjectReader
{
public:
    ObjectReader(const QJsonObject &object, const QString &location, ConfigLoadResult &result)
        : mObject(object)
        , mLocation(location)
        , mResult(result)
    {
    }

    void read(const QString &key, std::string &target)
    {
        const QJsonValue value = take(key);
        if (value.isString()) {
            target = value.toString().toStdString();
        } else if (!value.isUndefined()) {
            addError(key, "must be a text");
        }
    }

    void read(const QString &key, bool &target)
    {
        const QJsonValue value = take(key);
        if (value.isBool()) {
            target = value.toBool();
        } else if (!value.isUndefined()) {
            addError(key, "must be true or false");
        }
    }

    void read(const QString &key, int &target)
    {
        const QJsonValue value = take(key);
        if (value.isUndefined()) {
            return;
        }
        const double number = value.toDouble();
        if (!value.isDouble() || std::floor(number) != number
            || std::abs(number) > std::numeric_limits<int>::max()) {
            addError(key, "must be a whole number");
            return;
        }
        target = static_cast<int>(number);
    }

    QJsonObject readObject(const QString &key)
    {
        const QJsonValue value = take(key);
        if (!value.isUndefined() && !value.isObject()) {
            addError(key, "must be an object { ... }");
        }
        return value.toObject();
    }

    QJsonArray readArray(const QString &key)
    {
        const QJsonValue value = take(key);
        if (!value.isUndefined() && !value.isArray()) {
            addError(key, "must be a list [ ... ]");
        }
        return value.toArray();
    }

    void addError(const QString &key, const std::string &problem)
    {
        mResult.errors.push_back((mLocation + key).toStdString() + " " + problem);
    }

    // Call last: whatever hasn't been read by then is unknown.
    void warnAboutUnknownKeys()
    {
        const QStringList keys = mObject.keys();
        for (const QString &key : keys) {
            if (!mKnownKeys.contains(key)) {
                mResult.warnings.push_back("unknown setting \"" + (mLocation + key).toStdString() + "\" is ignored");
            }
        }
    }

private:
    QJsonValue take(const QString &key)
    {
        mKnownKeys.append(key);
        return mObject.value(key);
    }

    QJsonObject mObject;
    QString mLocation;
    ConfigLoadResult &mResult;
    QStringList mKnownKeys;
};

DetectorConfig parse(const QJsonObject &root, ConfigLoadResult &result)
{
    DetectorConfig config;
    ObjectReader reader(root, QString(), result);
    reader.read(QStringLiteral("boardName"), config.boardName);

    const QJsonArray cameras = reader.readArray(QStringLiteral("cameras"));
    for (qsizetype i = 0; i < cameras.size(); ++i) {
        const QString location = QStringLiteral("cameras[%1]").arg(i);
        if (!cameras.at(i).isObject()) {
            reader.addError(location, "must be an object { ... }");
            continue;
        }
        CameraConfig camera;
        ObjectReader cameraReader(cameras.at(i).toObject(), location + QLatin1Char('.'), result);
        cameraReader.read(QStringLiteral("name"), camera.name);
        cameraReader.read(QStringLiteral("path"), camera.path);
        cameraReader.read(QStringLiteral("enabled"), camera.enabled);
        cameraReader.warnAboutUnknownKeys();
        config.cameras.push_back(camera);
    }

    ObjectReader capture(reader.readObject(QStringLiteral("capture")), QStringLiteral("capture."), result);
    capture.read(QStringLiteral("width"), config.capture.width);
    capture.read(QStringLiteral("height"), config.capture.height);
    capture.read(QStringLiteral("framesPerSecond"), config.capture.framesPerSecond);
    capture.read(QStringLiteral("exposure"), config.capture.exposure);
    capture.read(QStringLiteral("whiteBalance"), config.capture.whiteBalance);
    capture.warnAboutUnknownKeys();

    ObjectReader logging(reader.readObject(QStringLiteral("logging")), QStringLiteral("logging."), result);
    std::string level = toString(config.logging.level);
    logging.read(QStringLiteral("level"), level);
    if (const auto parsed = logLevelFromString(level)) {
        config.logging.level = *parsed;
    } else {
        logging.addError(QStringLiteral("level"), "must be debug, info, warning or error");
    }
    logging.read(QStringLiteral("file"), config.logging.file);
    logging.warnAboutUnknownKeys();

    reader.warnAboutUnknownKeys();
    return config;
}

} // namespace

ConfigLoadResult loadConfig(const QString &path)
{
    ConfigLoadResult result;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        result.errors.push_back("cannot open the file: " + file.errorString().toStdString());
        return result;
    }
    const QByteArray content = file.readAll();

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(content, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        const auto line = content.left(parseError.offset).count('\n') + 1;
        result.errors.push_back("not valid JSON near line " + std::to_string(line) + ": "
                                + parseError.errorString().toStdString());
        return result;
    }
    if (!document.isObject()) {
        result.errors.push_back("the file must contain one object { ... }");
        return result;
    }

    const DetectorConfig config = parse(document.object(), result);
    // Values that couldn't be read would only cause misleading follow-ups.
    if (result.errors.empty()) {
        result.errors = validate(config);
    }
    if (result.errors.empty()) {
        result.config = config;
    }
    return result;
}

bool saveConfig(const DetectorConfig &config, const QString &path, std::string *error)
{
    QJsonArray cameras;
    for (const CameraConfig &camera : config.cameras) {
        cameras.append(QJsonObject {
            { QStringLiteral("name"), QString::fromStdString(camera.name) },
            { QStringLiteral("path"), QString::fromStdString(camera.path) },
            { QStringLiteral("enabled"), camera.enabled },
        });
    }
    const QJsonObject root {
        { QStringLiteral("boardName"), QString::fromStdString(config.boardName) },
        { QStringLiteral("cameras"), cameras },
        { QStringLiteral("capture"),
          QJsonObject {
              { QStringLiteral("width"), config.capture.width },
              { QStringLiteral("height"), config.capture.height },
              { QStringLiteral("framesPerSecond"), config.capture.framesPerSecond },
              { QStringLiteral("exposure"), config.capture.exposure },
              { QStringLiteral("whiteBalance"), config.capture.whiteBalance },
          } },
        { QStringLiteral("logging"),
          QJsonObject {
              { QStringLiteral("level"), QString::fromStdString(toString(config.logging.level)) },
              { QStringLiteral("file"), QString::fromStdString(config.logging.file) },
          } },
    };

    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    const QByteArray content = QJsonDocument(root).toJson();
    if (!file.open(QIODevice::WriteOnly) || file.write(content) != content.size() || !file.commit()) {
        if (error) {
            *error = file.errorString().toStdString();
        }
        return false;
    }
    return true;
}

} // namespace dartomat::detection
