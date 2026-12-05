export const byId = id => document.getElementById(id);
const labels = {state: 'Observed power', requested: 'Requested power',
  transmitted: 'Last transmitted power', heating: 'Heating'};
export function message(value) { byId('message').textContent = value; }
export function renderState(state) {
  if (!state || typeof state !== 'object' || Array.isArray(state)) throw new Error('Invalid state response');
  const list = byId('state-values');
  list.replaceChildren();
  for (const [key, value] of Object.entries(state)) {
    if (typeof value !== 'string') continue;
    const term = document.createElement('dt');
    const detail = document.createElement('dd');
    term.textContent = labels[key] || key;
    detail.textContent = value;
    list.append(term, detail);
  }
}
export function renderCommands(commands, execute) {
  if (!Array.isArray(commands) || !commands.every(value => typeof value === 'string')) throw new Error('Invalid capabilities');
  const controls = byId('controls');
  controls.replaceChildren();
  for (const command of commands) {
    const button = document.createElement('button');
    button.textContent = command;
    button.addEventListener('click', () => execute(command));
    controls.append(button);
  }
}
export function lock(value) {
  for (const button of byId('controls').querySelectorAll('button')) button.disabled = value;
  byId('diagnostics').disabled = value;
}
