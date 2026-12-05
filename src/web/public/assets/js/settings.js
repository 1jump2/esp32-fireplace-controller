import {translate, InterfaceError} from './language.js';
import {byId, message} from './ui.js';

export function clearSettings() {
  byId('settings-section').hidden = true;
  byId('settings-content').replaceChildren();
}
export function showSettings() {
  byId('settings-section').hidden = false;
}
export function renderSettings(html, save) {
  const doc = new DOMParser().parseFromString(html, 'text/html');
  const form = doc.getElementById('settings-form');
  if (!form || form.tagName !== 'FORM') throw new InterfaceError('settings_invalid');
  const content = byId('settings-content');
  content.replaceChildren(...Array.from(doc.body.children));
  form.addEventListener('submit', event => {
    event.preventDefault();
    save(new URLSearchParams(new FormData(form)).toString());
  });
}
export function settingsSaved(result) {
  if (result?.saved !== true || result?.restart_required !== true)
    throw new InterfaceError('settings_invalid');
  byId('settings-content').replaceChildren();
  message(translate('settings_saved'));
}
