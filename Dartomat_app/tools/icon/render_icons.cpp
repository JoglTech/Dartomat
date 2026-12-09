// Renders the SVG app icon to PNGs (and a Windows .ico) at the requested
// sizes. Small standalone helper used by build_icons.sh -- not part of the
// app build.
//
//   render_icons <in.svg> <out-dir> <size>...
//
// Writes <out-dir>/icon_<size>.png for every size, plus dartomat.ico
// (16-256 px) into <out-dir>.

#include <QGuiApplication>
#include <QImage>
#include <QImageWriter>
#include <QPainter>
#include <QSvgRenderer>
#include <cstdio>

static QImage render(QSvgRenderer &renderer, int size)
{
    QImage image(size, size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    renderer.render(&painter);
    return image;
}

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    if (argc < 4) {
        std::fprintf(stderr, "usage: render_icons <in.svg> <out-dir> <size>...\n");
        return 2;
    }

    QSvgRenderer renderer(QString::fromLocal8Bit(argv[1]));
    if (!renderer.isValid()) {
        std::fprintf(stderr, "cannot read %s\n", argv[1]);
        return 1;
    }
    const QString outDir = QString::fromLocal8Bit(argv[2]);

    for (int i = 3; i < argc; ++i) {
        const int size = QString::fromLocal8Bit(argv[i]).toInt();
        const QString path = outDir + QStringLiteral("/icon_%1.png").arg(size);
        if (size <= 0 || !render(renderer, size).save(path)) {
            std::fprintf(stderr, "cannot write %s\n", qPrintable(path));
            return 1;
        }
    }

    // Windows: a multi-size .ico is written frame by frame.
    QImageWriter ico(outDir + QStringLiteral("/dartomat.ico"), "ico");
    for (int size : { 256, 128, 64, 48, 32, 24, 16 }) {
        if (!ico.write(render(renderer, size))) {
            std::fprintf(stderr, "cannot write .ico: %s\n", qPrintable(ico.errorString()));
            return 1;
        }
    }
    return 0;
}
