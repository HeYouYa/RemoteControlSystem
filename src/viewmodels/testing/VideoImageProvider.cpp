#include "VideoImageProvider.h"
#include <QDebug>

namespace RCS {

VideoImageProvider::VideoImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
    // 创建一个默认的黑色图像
    m_image = QImage(1920, 1080, QImage::Format_RGB888);
    m_image.fill(Qt::black);
}

QImage VideoImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    Q_UNUSED(id);
    Q_UNUSED(requestedSize);
    
    QMutexLocker locker(&m_mutex);
    
    if (size) {
        *size = m_image.size();
    }
    
    return m_image;
}

void VideoImageProvider::updateImage(const QImage &image)
{
    QMutexLocker locker(&m_mutex);
    m_image = image;
}

} // namespace RCS

