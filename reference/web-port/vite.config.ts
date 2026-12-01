import { defineConfig } from 'vite';
import { fileURLToPath } from 'node:url';
export default defineConfig({
  base: './',
  // The optional Opus speech enhancer (4 MB) is never used; keep it out of the build.
  resolve: { alias: { '@wasm-audio-decoders/opus-ml': fileURLToPath(new URL('./src/audio/no-opus-ml.ts', import.meta.url)) } },
  worker: { format: 'es' },
  build: { target: 'es2020', assetsInlineLimit: 0, rollupOptions: { output: {
    manualChunks(id) { if (id.endsWith('/platform/yandex-bridge.js')) return 'yandex-bridge'; },
  } } },
});
