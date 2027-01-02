#pragma once
#include "engine/scene.h"
#include "game/sports.h"

class World;

Scene* makeTitleScene();
Scene* makeMainMenu(int sel = 0);
Scene* makeSetupScene(const MatchConfig* resume = nullptr);  // resume: volver al último personaje
Scene* makePositionsScene(const MatchConfig& cfg);  // Posizioak (pala): quién contra quién y los tantos
void rememberSetup(const MatchConfig& cfg);         // lo que "Jokatu" propone la próxima vez
Scene* makeMiiSelectTest(int players);  // prueba: la pantalla de elegir Mii
Scene* makeOnlineScene();  // online: entrar, salas con código y buscar rival
Scene* makeOnlinePreview(int page);  // prueba: sus pantallas sin servidor (1 menú, 2 código, 3 sala)
Scene* makeRecordsScene();
Scene* makeSettingsScene();
Scene* makeSwingTestScene();
Scene* makeMiiGalleryScene();  // prueba: Miis de cerca
Scene* makeAizkoScene(const MatchConfig& cfg);
Scene* makePalaScene(const MatchConfig& cfg);
Scene* makeWhipTestScene();  // pala: prueba del latigazo
Scene* makePanoramaScene(bool fronton);
Scene* makeDancesScene();       // prueba: los bailes y los lamentos de la victoria
Scene* makePelotariShowcase();  // prueba: animaciones del pelotari de cerca

// Escenario compartido (se construye una vez)
World& sharedWorld();
