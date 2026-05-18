import { EditBox, Font, Label, resources } from 'cc';

const FONT_PATH = 'fonts/game-font';
let cachedFont: Font | null = null;
let fontLoading = false;
const pendingLabels: Label[] = [];
const pendingEdits: EditBox[] = [];

function applyFontToLabel(label: Label, font: Font) {
    label.useSystemFont = false;
    label.font = font;
    label.enableWrapText = true;
}

function applyFontToEdit(edit: EditBox, font: Font) {
    edit.useSystemFont = false;
    if (edit.textLabel) {
        applyFontToLabel(edit.textLabel, font);
    }
    if (edit.placeholderLabel) {
        applyFontToLabel(edit.placeholderLabel, font);
    }
}

function flushPending(font: Font) {
    for (let i = 0; i < pendingLabels.length; i++) {
        applyFontToLabel(pendingLabels[i], font);
    }
    for (let i = 0; i < pendingEdits.length; i++) {
        applyFontToEdit(pendingEdits[i], font);
    }
    pendingLabels.length = 0;
    pendingEdits.length = 0;
}

function loadGameFont(onReady: (font: Font) => void) {
    if (cachedFont) {
        onReady(cachedFont);
        return;
    }
    if (fontLoading) {
        return;
    }
    fontLoading = true;
    resources.load(FONT_PATH, Font, (err, font) => {
        fontLoading = false;
        if (err || !font) {
            console.warn('[UiText] load font failed, fallback system font:', err);
            return;
        }
        cachedFont = font;
        flushPending(font);
        onReady(font);
    });
}

/** Apply Chinese-capable font to Label (TTF in resources, fallback system font). */
export function applyUiFont(label: Label | null | undefined) {
    if (!label) {
        return;
    }
    if (cachedFont) {
        applyFontToLabel(label, cachedFont);
        return;
    }
    pendingLabels.push(label);
    label.useSystemFont = true;
    label.fontFamily = 'Microsoft YaHei';
    loadGameFont(() => {
        if (cachedFont) {
            applyFontToLabel(label, cachedFont);
        }
    });
}

export function applyEditBoxFont(edit: EditBox | null | undefined) {
    if (!edit) {
        return;
    }
    if (cachedFont) {
        applyFontToEdit(edit, cachedFont);
        return;
    }
    pendingEdits.push(edit);
    edit.useSystemFont = true;
    loadGameFont(() => {
        if (cachedFont) {
            applyFontToEdit(edit, cachedFont);
        }
    });
}

/** Preload font at game start. */
export function preloadGameFont() {
    loadGameFont(() => {});
}
