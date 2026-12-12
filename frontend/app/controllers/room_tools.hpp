#pragma once

#include "golarion/play/room.hpp"
#include <QImage>
#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class RoomTools : public QObject
{
    Q_OBJECT
    QML_ELEMENT
public:
    Q_INVOKABLE QString pixel(const QImage &image, double u, double v) const
    {
        if (image.isNull() || !(u >= 0 && u < 1 && v >= 0 && v < 1)) return {};
        return image.pixelColor(int(u*image.width()), int(v*image.height())).name();
    }

    Q_INVOKABLE bool overlaps(int left, int right, int top, int bottom, const QVariantList &points, bool text, double size, double aspect) const
    {
        using namespace golarion::play;
        const Room room{"", left, right, top, bottom};
        RoomAnnotation annotation{text ? AnnotationKind::Text : AnnotationKind::Stroke, RoomLayer::Map, {}, {}, {}, {}, size, size, aspect};
        for (const auto &value : points) {
            const auto p = value.toPointF();
            annotation.points.push_back({p.x(), p.y()});
        }
        return room.overlapsAnnotation(annotation);
    }
};
