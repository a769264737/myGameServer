import { director, Director } from 'cc';
import './proto/ProtoRegistry';
import { preloadGameFont } from './common/UiText';
import { preloadBattleOrbs } from './game/BattleOrbAssets';
import { GameApp } from './GameApp';

preloadGameFont();
preloadBattleOrbs();

function ensureGameAppOnCanvas() {
    const scene = director.getScene();
    if (!scene) {
        return;
    }
    const canvas = scene.getChildByName('Canvas');
    if (!canvas) {
        return;
    }
    if (!canvas.getComponent(GameApp)) {
        canvas.addComponent(GameApp);
    }
}

director.on(Director.EVENT_AFTER_SCENE_LAUNCH, () => {
    ensureGameAppOnCanvas();
});

if (director.getScene()) {
    ensureGameAppOnCanvas();
}
