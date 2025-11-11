#ifndef VIDEOIMAGEPROVIDER_H
#define VIDEOIMAGEPROVIDER_H

#include <QQuickImageProvider>
#include <QImage>
#include <QMutex>

namespace RCS {

/**
 * @brief 视频图像提供者 - 为QML提供视频帧
 */
class VideoImageProvider : public QQuickImageProvider
{
public:
    VideoImageProvider();
    
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
    
    void updateImage(const QImage &image);
    
private:
    QImage m_image;
    QMutex m_mutex;
};

} // namespace RCS

#endif // VIDEOIMAGEPROVIDER_H

