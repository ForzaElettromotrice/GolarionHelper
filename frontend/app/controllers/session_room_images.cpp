#include "session_controller.hpp"

using namespace golarion::play;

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
    try { roomImageEditReplies_.push_back({placementId, session_.moveRoomImage(currentRoom().value("name").toString().toStdString(), placementId.toStdString(), x, y)}); }
    catch (const std::exception &) {
        emit roomImageEditRejected(placementId);
        setErrorMessage(tr("Impossibile spostare l’immagine."));
    }
}

void SessionController::rotateRoomImage(const QString &placementId, double angle)
{
    const auto list = session_.toView<SessionSection::Rooms>();
    if (!list || placementId.isEmpty()) { emit roomImageEditRejected(placementId); return; }
    try { roomImageEditReplies_.push_back({placementId, session_.rotateRoomImage(currentRoom().value("name").toString().toStdString(), placementId.toStdString(), angle)}); }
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
    try { roomImageEditReplies_.push_back({placementId, session_.flipRoomImage(currentRoom().value("name").toString().toStdString(), placementId.toStdString())}); }
    catch (const std::exception &) {
        emit roomImageEditRejected(placementId);
        setErrorMessage(tr("Impossibile specchiare l’immagine."));
    }
}

void SessionController::resizeRoomImage(const QString &placementId, double width, double height)
{
    const auto list = session_.toView<SessionSection::Rooms>();
    if (!list || placementId.isEmpty()) { emit roomImageEditRejected(placementId); return; }
    try { roomImageEditReplies_.push_back({placementId, session_.resizeRoomImage(currentRoom().value("name").toString().toStdString(), placementId.toStdString(), width, height)}); }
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
