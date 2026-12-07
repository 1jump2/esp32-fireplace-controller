import {label, InterfaceError} from './language.js';
export const byId = id => document.getElementById(id);
export function message(value) { byId('message').textContent = value; }
export function renderState(state) {
  if (!state || typeof state !== 'object' || Array.isArray(state)) throw new InterfaceError('invalid_state');
  const list = byId('state-values');
  list.replaceChildren();
  for (const [key, value] of Object.entries(state)) {
    if (typeof value !== 'string') continue;
    const term = document.createElement('dt');
    const detail = document.createElement('dd');
    term.textContent = label('state_' + key, 'unknown_field');
    detail.textContent = label('state_' + value.toLowerCase(), 'unknown_value');
    list.append(term, detail);
  }
}
export function renderCommands(commands, execute) {
  if (!Array.isArray(commands) || !commands.every(value => typeof value === 'string')) throw new InterfaceError('invalid_capabilities');
  const controls = byId('controls');
  controls.replaceChildren();
  for (const command of commands) {
    const button = document.createElement('button');
    button.textContent = label('command_' + command.toLowerCase(), 'unknown_command');
    button.addEventListener('click', () => execute(command));
    controls.append(button);
  }
}
export function lock(value, radioUnavailable = false) {
  for (const button of byId('controls').querySelectorAll('button')) button.disabled = value || radioUnavailable;
  byId('diagnostics').disabled = value;
  byId('settings-load').disabled = value;
  for (const button of byId('settings-content').querySelectorAll('button')) button.disabled = value;
}
