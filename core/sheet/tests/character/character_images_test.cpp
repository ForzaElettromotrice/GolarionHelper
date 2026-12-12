#include "golarion/character/character_sheet.hpp"

#include <cassert>
#include <stdexcept>

int main()
{
    using namespace golarion;

    CharacterSheet sheet;
    assert(!sheet.portrait());
    assert(!sheet.token());

    const CharacterImage portrait{CharacterImageFormat::Jpeg, {0xff, 0xd8, 0xff}};
    const CharacterImage token{CharacterImageFormat::WebP, {'R', 'I', 'F', 'F'}};
    sheet.setPortrait(portrait);
    sheet.setToken(token);
    assert(sheet.portrait() == portrait);
    assert(sheet.token() == token);

    CharacterSheet restored(sheet.toSaveData(), ClassDefinitionManager::instance());
    assert(restored.portrait() == portrait);
    assert(restored.token() == token);

    restored.clearPortrait();
    restored.clearToken();
    assert(!restored.portrait());
    assert(!restored.token());

    bool rejected = false;
    try { sheet.setPortrait(CharacterImage{CharacterImageFormat::Png, {}}); }
    catch (const std::invalid_argument &) { rejected = true; }
    assert(rejected);
}
