const theme = document.getElementById('theme');
const themeControls = document.querySelectorAll('#theme, #settings-theme');
const fontSizeControl = document.getElementById('settings-font-size');
const settings = document.getElementById('settings');
if (settings) {
    document.getElementById('settings-button').addEventListener('click', () => settings.showModal());
}
const themeKey = 'code-similarity-theme';
const fontSizeKey = 'code-similarity-font-size';
const legacyHomeThemeKey = 'code-similarity-home-theme';
const defaultTheme = 'light';
const prefersLight = matchMedia('(prefers-color-scheme: light)');

function applyTheme(preference) {
    const selected = ['light', 'dark'].includes(preference) ? preference : 'system';
    for (const control of themeControls) control.value = selected;
    document.documentElement.dataset.theme = selected === 'system'
        ? (prefersLight.matches ? 'light' : 'dark') : selected;
}

function syncTheme() {
    try {
        applyTheme(localStorage.getItem(themeKey) ?? localStorage.getItem(legacyHomeThemeKey) ?? defaultTheme);
    } catch (error) {
        console.warn('Theme preference could not be read.', error);
        applyTheme(theme.value || defaultTheme);
    }
}
syncTheme();
prefersLight.addEventListener('change', () => applyTheme(theme.value));
for (const control of themeControls) {
    control.disabled = false;
    control.addEventListener('change', () => {
        applyTheme(control.value);
        try {
            localStorage.setItem(themeKey, control.value);
        } catch (error) {
            console.warn('Theme preference could not be saved.', error);
        }
    });
}

function applyFontSize(preference) {
    const size = ['small', 'large'].includes(preference) ? preference : 'medium';
    document.documentElement.dataset.fontSize = size;
    if (fontSizeControl) fontSizeControl.value = size;
}

function syncFontSize() {
    try {
        applyFontSize(localStorage.getItem(fontSizeKey));
    } catch (error) {
        console.warn('Font size preference could not be read.', error);
        applyFontSize(document.documentElement.dataset.fontSize);
    }
}
syncFontSize();
if (fontSizeControl) {
    fontSizeControl.disabled = false;
    fontSizeControl.addEventListener('change', () => {
        applyFontSize(fontSizeControl.value);
        try {
            localStorage.setItem(fontSizeKey, fontSizeControl.value);
        } catch (error) {
            console.warn('Font size preference could not be saved.', error);
        }
    });
}

window.addEventListener('storage', event => {
    if (event.key === themeKey || event.key === null) syncTheme();
    if (event.key === fontSizeKey || event.key === null) syncFontSize();
});
window.addEventListener('pageshow', () => {
    // History navigation can restore old select values after pageshow.
    setTimeout(() => {
        syncTheme();
        syncFontSize();
    }, 0);
});
