export async function bootstrap() {
  const response = await fetch('/web-config', {cache: 'no-store', signal: AbortSignal.timeout(10000)});
  if (!response.ok) throw new Error('Configuration unavailable');
  const config = await response.json();
  if (typeof config.apiBase !== 'string' || !config.apiBase.startsWith('/') ||
      !['pollMs', 'requestTimeoutMs', 'minTokenLength', 'maxTokenLength'].every(key =>
        Number.isSafeInteger(config[key]) && config[key] > 0)) throw new Error('Invalid web configuration');
  return config;
}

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
      if (!response.ok) throw new Error('Request rejected (HTTP ' + response.status + ')');
      return text ? await response.text() : await response.json();
    } finally {
      clearTimeout(timeout);
      sessionSignal?.removeEventListener('abort', cancel);
    }
  };
}
