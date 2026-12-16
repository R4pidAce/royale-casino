// Talks to the game engines. Two interchangeable backends:
//   "http": the native C++ server (Blackjack.exe), used when /api/ exists.
//   "wasm": the same C++ engines compiled to WebAssembly, used on a plain static website.
// Endpoints are relative to /api/, for example get('roulette/state') or post('bet', { amount: 500 }).

let backendPromise = null;

async function detectBackend() {
  // The website build sets this to "wasm"; the exe leaves it on "auto" and finds its native server.
  if (document.querySelector('meta[name="royale-backend"]')?.content === 'wasm') return wasmBackend();
  try {
    const res = await fetch('api/state', { headers: { 'X-Requested-With': 'royale' }, cache: 'no-store' });
    if (res.ok && (res.headers.get('content-type') || '').includes('json')) return httpBackend();
  } catch {
    // no native server: fall through to WebAssembly
  }
  return wasmBackend();
}

function httpBackend() {
  return {
    name: 'http',
    async call(method, endpoint, query) {
      const res = await fetch('api/' + endpoint + (query ? '?' + query : ''), {
        method,
        headers: { 'X-Requested-With': 'royale' },
        cache: 'no-store',
      });
      return { status: res.status, text: await res.text() };
    },
  };
}

async function wasmBackend() {
  let create;
  try {
    ({ default: create } = await import('../wasm/royale.js'));
  } catch {
    throw new Error('The game engine could not be loaded. Please reload the page.');
  }
  const mod = await create();
  const request = mod.cwrap('bj_request', 'string', ['string', 'string', 'string']);
  const status = mod.cwrap('bj_status', 'number', []);
  return {
    name: 'wasm',
    async call(method, endpoint, query) {
      const text = request(method, '/api/' + endpoint, query || '');
      return { status: status(), text };
    },
  };
}

async function call(method, endpoint, params) {
  backendPromise ??= detectBackend();
  const backend = await backendPromise;
  const query = params ? new URLSearchParams(params).toString() : '';
  const { status, text } = await backend.call(method, endpoint, query);
  let data;
  try {
    data = JSON.parse(text);
  } catch {
    throw new Error('Unexpected response from the game engine');
  }
  if (status < 200 || status >= 300) throw new Error(data.error || 'Request failed');
  return data;
}

export const get = (endpoint, params) => call('GET', endpoint, params);
export const post = (endpoint, params) => call('POST', endpoint, params);
