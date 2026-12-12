#include "session_controller.hpp"
#include <QPointF>
#include <QFontMetricsF>

using namespace golarion::play;

void SessionController::transformRoomAnnotation(bool isText, const QString &id, double x, double y, double size)
{
    const auto room = currentRoom().value("name").toString().toStdString();
    try { roomGeometryEditReplies_.push_back({id, isText ? session_.transformRoomText(room, id.toStdString(), {x,y}, size) : session_.transformRoomStroke(room, id.toStdString(), {x,y}, size), true}); }
    catch (const std::exception &) { emit roomAnnotationEditRejected(id); setErrorMessage(tr("Impossibile modificare l’annotazione.")); }
}

void SessionController::addRoomAnnotation(bool isText, int layer, const QString &color, const QVariantList &points, const QString &text)
{
    RoomAnnotation a{isText ? AnnotationKind::Text : AnnotationKind::Stroke, static_cast<RoomLayer>(layer), color.toStdString(), {}, text.toStdString(), {}};
    if (isText) {
        QFont font(QStringLiteral("sans-serif"));
        font.setPixelSize(100);
        a.textAspect = std::max(0.01, QFontMetricsF(font).horizontalAdvance(text)/100);
    }
    for (const auto &v : points) { const auto p = v.toPointF(); a.points.push_back({p.x(), p.y()}); }
    try { roomEditReplies_.push_back(session_.addRoomAnnotation(currentRoom().value("name").toString().toStdString(), std::move(a))); }
    catch (const std::exception &) { setErrorMessage(tr("Impossibile aggiungere l’annotazione.")); }
}

void SessionController::updateToken(const QString &placementId, TokenEdit action, const QVariant &value)
{
    nlohmann::json v;
    switch (action) {
        case TokenEdit::Name: v = value.toString().trimmed().toStdString(); break;
        case TokenEdit::ShowName: case TokenEdit::ShowHealth: case TokenEdit::Linked: v = value.toBool(); break;
        case TokenEdit::Heal: case TokenEdit::Damage: case TokenEdit::NonLethal: v = value.toInt(); break;
        default: return;
    }
    try { roomEditReplies_.push_back(session_.updateToken(currentRoom().value("name").toString().toStdString(), placementId.toStdString(), static_cast<TokenAction>(action), std::move(v))); }
    catch (const std::exception &) { setErrorMessage(tr("Impossibile modificare il token.")); }
}

void SessionController::placeRoomImage(const QString &id, double x, double y, double width, double height, int layer)
{
    const auto list = session_.toView<SessionSection::Rooms>();
    if (!list || id.isEmpty() || layer < 0 || layer > 2) return;
    try { roomEditReplies_.push_back(session_.placeRoomImage(currentRoom().value("name").toString().toStdString(), id.toStdString(), x, y, width, height, static_cast<RoomLayer>(layer))); }
    catch (const std::exception &) { setErrorMessage(tr("Impossibile piazzare l’immagine.")); }
}

void SessionController::setRoomImageLayer(const QString &placementId, int layer)
{
    const auto list = session_.toView<SessionSection::Rooms>();
    if (!list || placementId.isEmpty() || layer < 0 || layer > 2) return;
    try { roomEditReplies_.push_back(session_.setRoomImageLayer(currentRoom().value("name").toString().toStdString(), placementId.toStdString(), static_cast<RoomLayer>(layer))); }
    catch (const std::exception &) { setErrorMessage(tr("Impossibile cambiare il livello dell’immagine.")); }
}

void SessionController::moveRoomImage(const QString &placementId, double x, double y)
{
    const auto list = session_.toView<SessionSection::Rooms>();
    if (!list || placementId.isEmpty()) { emit roomImageEditRejected(placementId); return; }
    try { roomGeometryEditReplies_.push_back({placementId, session_.moveRoomImage(currentRoom().value("name").toString().toStdString(), placementId.toStdString(), x, y)}); }
    catch (const std::exception &) {
        emit roomImageEditRejected(placementId);
        setErrorMessage(tr("Impossibile spostare l’immagine."));
    }
}

void SessionController::rotateRoomImage(const QString &placementId, double angle)
{
    const auto list = session_.toView<SessionSection::Rooms>();
    if (!list || placementId.isEmpty()) { emit roomImageEditRejected(placementId); return; }
    try { roomGeometryEditReplies_.push_back({placementId, session_.rotateRoomImage(currentRoom().value("name").toString().toStdString(), placementId.toStdString(), angle)}); }
    catch (const std::exception &) {
        emit roomImageEditRejected(placementId);
        setErrorMessage(tr("Impossibile ruotare l’immagine."));
    }
}

void SessionController::reorderRoomImage(const QString &placementId, bool forward)
{
    const auto list = session_.toView<SessionSection::Rooms>();
    if (!list || placementId.isEmpty()) return;
    try { roomEditReplies_.push_back(session_.reorderRoomImage(currentRoom().value("name").toString().toStdString(), placementId.toStdString(), forward ? LayerStep::Forward : LayerStep::Backward)); }
    catch (const std::exception &) { setErrorMessage(tr("Impossibile cambiare l’ordine dell’immagine.")); }
}

void SessionController::flipRoomImage(const QString &placementId)
{
    const auto list = session_.toView<SessionSection::Rooms>();
    if (!list || placementId.isEmpty()) { emit roomImageEditRejected(placementId); return; }
    try { roomGeometryEditReplies_.push_back({placementId, session_.flipRoomImage(currentRoom().value("name").toString().toStdString(), placementId.toStdString())}); }
    catch (const std::exception &) {
        emit roomImageEditRejected(placementId);
        setErrorMessage(tr("Impossibile specchiare l’immagine."));
    }
}

void SessionController::resizeRoomImage(const QString &placementId, double width, double height)
{
    const auto list = session_.toView<SessionSection::Rooms>();
    if (!list || placementId.isEmpty()) { emit roomImageEditRejected(placementId); return; }
    try { roomGeometryEditReplies_.push_back({placementId, session_.resizeRoomImage(currentRoom().value("name").toString().toStdString(), placementId.toStdString(), width, height)}); }
    catch (const std::exception &) {
        emit roomImageEditRejected(placementId);
        setErrorMessage(tr("Impossibile ridimensionare l’immagine."));
    }
}

void SessionController::deleteRoomImage(const QString &placementId)
{
    const auto list = session_.toView<SessionSection::Rooms>();
    if (!list || placementId.isEmpty()) return;
    try { roomEditReplies_.push_back(session_.deleteRoomImage(currentRoom().value("name").toString().toStdString(), placementId.toStdString())); }
    catch (const std::exception &) { setErrorMessage(tr("Impossibile rimuovere l’immagine.")); }
}
