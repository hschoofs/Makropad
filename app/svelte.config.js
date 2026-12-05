// Statische Seite (SPA) fuer die Desktop-App (Tauri) und die Web-App (GitHub Pages).
// See: https://svelte.dev/docs/kit/single-page-apps
// See: https://v2.tauri.app/start/frontend/sveltekit/ for more info
import adapter from "@sveltejs/adapter-static";
import { vitePreprocess } from "@sveltejs/vite-plugin-svelte";

/** @type {import('@sveltejs/kit').Config} */
const config = {
  preprocess: vitePreprocess(),
  kit: {
    adapter: adapter({
      fallback: "index.html",
    }),
    paths: {
      // GitHub Pages liefert die Seite unter /<Repository>/ aus (wird beim Bauen gesetzt, z. B. BASE_PATH=/Makropad)
      base: process.env.BASE_PATH ?? "",
    },
  },
};

export default config;
