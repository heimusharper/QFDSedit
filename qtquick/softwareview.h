#pragma once
#include <QImage>
#include <QQuickPaintedItem>
#include <QVector3D>
#include <QVariantMap>
#include <array>
#include <vector>

// The software backend runs on the GUI thread. Keep the last depth-tested frame
// for picking, so selecting an object follows the same order as painting.
class SoftwareView : public QQuickPaintedItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QVariantMap groups MEMBER groups NOTIFY groupsChanged FINAL)
    Q_PROPERTY(QVariantList clipRange MEMBER clipRange NOTIFY cameraChanged FINAL)
    Q_PROPERTY(int layerMask MEMBER layerMask NOTIFY cameraChanged FINAL)
    Q_PROPERTY(int cursor MEMBER cursor NOTIFY selectionChanged FINAL)
    Q_PROPERTY(QVariantMap checks MEMBER checks NOTIFY selectionChanged FINAL)
    Q_PROPERTY(QVector3D target MEMBER target NOTIFY cameraChanged FINAL)
    Q_PROPERTY(double pitch MEMBER pitch NOTIFY cameraChanged FINAL)
    Q_PROPERTY(double yaw MEMBER yaw NOTIFY cameraChanged FINAL)
    Q_PROPERTY(double zoom MEMBER zoom NOTIFY cameraChanged FINAL)
public:
    explicit SoftwareView(QQuickItem *parent=nullptr);
    void paint(QPainter *painter) override;
    Q_INVOKABLE QVariant pick(double x, double y) const;

signals:
    void groupsChanged();
    void cameraChanged();
    void selectionChanged();

private:
    struct Part {
        QVector3D pos, half;
        QColor tint;
        int layer, start, end;
        float low, high;
        QVariantMap source;
        std::array<QColor,3> colors;
    };
    QVariantList clipRange;
    QImage frame;
    std::vector<int> hits;
    QVariantMap groups, checks;
    QVector3D target;
    double pitch=0, yaw=0, zoom=1;
    int layerMask=31, cursor=-1;
    std::vector<Part> parts;
    QSizeF lastSize;
    bool dirty=true;
    void rebuild();
    void project();
    void recolor();
};
