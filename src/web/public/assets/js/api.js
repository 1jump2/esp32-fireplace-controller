import {InterfaceError} from './language.js';

export function createApi(config, token = '', sessionSignal) {
  return async function request(path, options = {}, text = false) {
    const controller = new AbortController();
    const cancel = () => controller.abort();
    if (sessionSignal?.aborted) cancel();
    sessionSignal?.addEventListener('abort', cancel, {once: true});
    const timeout = setTimeout(cancel, config.requestTimeoutMs);
    try {
      const response = await fetch(config.apiBase + path, {
        ...options, cache: 'no-store', signal: controller.signal,
        headers: {...options.headers, ...(token ? {Authorization: 'Bearer ' + token} : {})}
      });
      if (!response.ok) throw new InterfaceError('request_rejected', {status: response.status});
      return text ? await response.text() : await response.json();
    } finally {
      clearTimeout(timeout);
      sessionSignal?.removeEventListener('abort', cancel);
    }
  };
}
