const messages = new Map(
  Array.from(document.getElementById('interface-messages').content.querySelectorAll('[data-key]'),
    node => [node.dataset.key, node.textContent])
);

export function translate(key, values = {}) {
  const text = messages.get(key);
  if (text === undefined) throw new Error('Missing translation: ' + key);
  return text.replace(/\{([a-z_]+)\}/g, (match, name) =>
    Object.prototype.hasOwnProperty.call(values, name) ? String(values[name]) : match);
}

export function label(key, fallback) {
  return translate(messages.has(key) ? key : fallback);
}

export function errorMessage(error) {
  return error instanceof InterfaceError ? translate(error.key, error.values) : translate('request_failed');
}

export class InterfaceError extends Error {
  constructor(key, values = {}) {
    super(key);
    this.key = key;
    this.values = values;
  }
}
