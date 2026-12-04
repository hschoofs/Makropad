<script lang="ts">
  import { onDestroy, onMount } from "svelte";
  import { open } from "@tauri-apps/plugin-dialog";
  import { getCurrentWebview } from "@tauri-apps/api/webview";
  import type { UnlistenFn } from "@tauri-apps/api/event";
  import Icon from "$lib/components/Icon.svelte";
  import { device, errorText } from "$lib/device.svelte";
  import {
    IMAGE_EXTENSIONS,
    cachedPreview,
    discardGif,
    formatBytes,
    formatDuration,
    loadPreview,
    prunePreviewCache,
    nameError,
    onUploadProgress,
    prepareGif,
    preparedUrl,
    rememberPreview,
    uploadGif,
    type DeviceGif,
    type Fit,
    type PreparedGif,
  } from "$lib/gifs";
  import { toasts } from "$lib/toast.svelte";

  // ---------- GIFs auf dem Geraet ----------
  let gifs = $state<DeviceGif[]>([]);
  let freeKb = $state(0);
  let loaded = $state(false);
  let loading = $state(false);
  let previews = $state<Record<string, string>>({});
  let confirmDelete = $state<string | null>(null);
  let busyName = $state<string | null>(null);

  const enabledCount = $derived(gifs.filter((g) => g.enabled).length);
  const maxBytes = $derived(device.status.info?.gif_max_bytes ?? 4 * 1024 * 1024);

  $effect(() => {
    if (device.connected && !loaded && !loading) loadList();
    if (!device.connected) loaded = false;
  });

  async function loadList() {
    loading = true;
    try {
      const res = await device.request<{ gifs: DeviceGif[]; storage_free_kb: number }>("list_gifs");
      gifs = res.gifs;
      freeKb = res.storage_free_kb;
      loaded = true;
      prunePreviewCache(gifs).catch(() => {});
      for (const g of gifs) {
        const key = g.name;
        const cached = cachedPreview(g);
        if (cached) previews[key] = cached;
        else
          loadPreview(g)
            .then((url) => (previews[key] = url))
            .catch(() => {});
      }
    } catch (e) {
      toasts.error(errorText(e));
    } finally {
      loading = false;
    }
  }

  async function setEnabled(gif: DeviceGif, enabled: boolean) {
    busyName = gif.name;
    try {
      await device.request("set_gif", { name: gif.name, enabled });
      gif.enabled = enabled;
    } catch (e) {
      toasts.error(errorText(e));
    } finally {
      busyName = null;
    }
  }

  async function remove(gif: DeviceGif) {
    confirmDelete = null;
    busyName = gif.name;
    try {
      await device.request("delete", { name: gif.name });
      toasts.success(`${gif.name} gelöscht`);
      await loadList();
      device.refreshInfo().catch(() => {});
    } catch (e) {
      toasts.error(errorText(e));
    } finally {
      busyName = null;
    }
  }

  // ---------- Neue GIFs (aufbereiten und hochladen) ----------
  interface Staged {
    key: number;
    path: string;
    fileName: string;
    fit: Fit;
    name: string;
    status: "preparing" | "ready" | "uploading" | "error";
    prepared?: PreparedGif;
    url?: string;
    error?: string;
    progress: number; // 0..1
  }

  let staged = $state<Staged[]>([]);
  let nextKey = 1;
  let dragging = $state(false);
  let unlisten: UnlistenFn[] = [];

  const stagedReady = $derived(staged.filter((s) => s.status === "ready" && !nameError(s.name)));

  function fileNameOf(path: string) {
    return path.split(/[\\/]/).pop() ?? path;
  }

  function addFiles(paths: string[]) {
    const images = paths.filter((p) => IMAGE_EXTENSIONS.includes(p.split(".").pop()?.toLowerCase() ?? ""));
    if (images.length < paths.length) toasts.error("Nur GIF-, PNG-, JPG- und WebP-Dateien werden unterstützt.");
    for (const path of images) {
      const item: Staged = {
        key: nextKey++,
        path,
        fileName: fileNameOf(path),
        fit: "cover",
        name: "",
        status: "preparing",
        progress: 0,
      };
      staged.push(item);
      prepare(staged[staged.length - 1]);
    }
  }

  async function prepare(item: Staged) {
    item.status = "preparing";
    item.error = undefined;
    try {
      const prepared = await prepareGif(item.path, item.fit, maxBytes);
      const url = await preparedUrl(prepared.id);
      if (item.prepared) discardGif(item.prepared.id);
      if (item.url) URL.revokeObjectURL(item.url);
      item.prepared = prepared;
      item.url = url;
      if (!item.name) item.name = prepared.name;
      item.status = "ready";
    } catch (e) {
      item.status = "error";
      item.error = String(e);
    }
  }

  function setFit(item: Staged, fit: Fit) {
    if (item.fit === fit || item.status === "preparing" || item.status === "uploading") return;
    item.fit = fit;
    prepare(item);
  }

  function unstage(item: Staged, keepUrl = false) {
    if (item.prepared) discardGif(item.prepared.id);
    if (item.url && !keepUrl) URL.revokeObjectURL(item.url);
    staged = staged.filter((s) => s.key !== item.key);
  }

  async function upload(item: Staged) {
    if (!item.prepared || nameError(item.name)) return;
    item.status = "uploading";
    item.progress = 0;
    try {
      await uploadGif(item.prepared.id, item.name.trim());
      rememberPreview({ name: item.name.trim(), size: item.prepared.bytes }, item.url!);
      toasts.success(`${item.name} hochgeladen`);
      item.prepared = undefined; // im Rust-Teil bereits entfernt
      unstage(item, true);
      await loadList();
      device.refreshInfo().catch(() => {});
    } catch (e) {
      item.status = "ready";
      toasts.error(errorText(e));
    }
  }

  async function uploadAll() {
    for (const item of stagedReady) {
      await upload(item);
    }
  }

  async function pickFiles() {
    const result = await open({
      multiple: true,
      filters: [{ name: "Bilder und GIFs", extensions: IMAGE_EXTENSIONS }],
    });
    if (result) addFiles(Array.isArray(result) ? result : [result]);
  }

  function exists(name: string) {
    return gifs.some((g) => g.name.toLowerCase() === name.trim().toLowerCase());
  }

  onMount(async () => {
    unlisten.push(
      await onUploadProgress((p) => {
        const item = staged.find((s) => s.prepared?.id === p.id);
        if (item) item.progress = p.sent / p.total;
      }),
    );
    unlisten.push(
      await getCurrentWebview().onDragDropEvent((e) => {
        const t = e.payload.type;
        if (t === "enter" || t === "over") dragging = true;
        else if (t === "leave") dragging = false;
        else if (t === "drop") {
          dragging = false;
          if (device.connected) addFiles(e.payload.paths);
        }
      }),
    );
  });

  onDestroy(() => {
    unlisten.forEach((u) => u());
    for (const s of staged) {
      if (s.prepared) discardGif(s.prepared.id);
      if (s.url) URL.revokeObjectURL(s.url);
    }
  });
</script>

<div class="page">
  <div class="page-header">
    <div>
      <h1>GIFs</h1>
      <p>Der Bildschirmschoner zeigt alle aktiven GIFs nacheinander. Ohne aktive GIFs erscheinen die Ringe.</p>
    </div>
    <button class="btn primary" onclick={pickFiles} disabled={!device.connected}>+ GIFs hinzufügen</button>
  </div>

  {#if !device.connected}
    <div class="card empty">Verbinde das Makropad per USB, um GIFs zu verwalten.</div>
  {:else}
    {#if staged.length}
      <section class="staging card">
        <div class="staging-head">
          <div class="card-title">Neu – noch nicht auf dem Makropad</div>
          {#if staged.length > 1}
            <button class="btn small primary" onclick={uploadAll} disabled={stagedReady.length === 0}>
              Alle hochladen ({stagedReady.length})
            </button>
          {/if}
        </div>
        {#each staged as item (item.key)}
          <div class="staged">
            <div class="round" class:busy={item.status === "preparing"}>
              {#if item.url}<img src={item.url} alt="" />{/if}
              {#if item.status === "preparing"}<div class="spinner"></div>{/if}
            </div>
            <div class="staged-body">
              <div class="staged-row">
                <input
                  class="input name-input"
                  bind:value={item.name}
                  disabled={item.status !== "ready"}
                  placeholder={item.fileName}
                />
                <div class="segmented" role="group" aria-label="Zuschnitt">
                  <button class:on={item.fit === "cover"} onclick={() => setFit(item, "cover")}>Füllen</button>
                  <button class:on={item.fit === "contain"} onclick={() => setFit(item, "contain")}>Einpassen</button>
                </div>
              </div>
              {#if item.status === "error"}
                <span class="error">{item.error}</span>
              {:else if item.status === "preparing"}
                <span class="hint">Bereite {item.fileName} auf …</span>
              {:else if item.prepared}
                <span class="hint">
                  {item.prepared.frames === 1 ? "Standbild" : `${item.prepared.frames} Bilder · ${formatDuration(item.prepared.duration_ms)}`}
                  · {formatBytes(item.prepared.bytes)} (Original {formatBytes(item.prepared.original_bytes)})
                </span>
                {#if item.prepared.reduced}
                  <span class="warn">Jedes zweite Bild wurde weggelassen, damit das GIF auf das Makropad passt.</span>
                {/if}
                {#if nameError(item.name)}
                  <span class="error">{nameError(item.name)}</span>
                {:else if exists(item.name)}
                  <span class="warn">Ersetzt das vorhandene GIF mit diesem Namen.</span>
                {/if}
              {/if}
              {#if item.status === "uploading"}
                <div class="progress"><div style:width="{item.progress * 100}%"></div></div>
              {/if}
            </div>
            <div class="staged-actions">
              <button class="btn small ghost" onclick={() => unstage(item)} disabled={item.status === "uploading"}>
                Verwerfen
              </button>
              <button
                class="btn small primary"
                onclick={() => upload(item)}
                disabled={item.status !== "ready" || !!nameError(item.name)}
              >
                {item.status === "uploading" ? `${Math.round(item.progress * 100)} %` : "Hochladen"}
              </button>
            </div>
          </div>
        {/each}
      </section>
    {/if}

    <div class="list-head">
      <span>
        {gifs.length} GIFs · {enabledCount} aktiv
      </span>
      <span class="hint">{formatBytes(freeKb * 1024)} frei</span>
    </div>

    {#if loaded && gifs.length === 0}
      <button class="dropzone" onclick={pickFiles}>
        <Icon name="image" size={34} />
        <strong>Noch keine GIFs auf dem Makropad</strong>
        <span>Dateien hierher ziehen oder klicken zum Auswählen</span>
      </button>
    {:else}
      <div class="grid">
        {#each gifs as gif (gif.name)}
          <div class="gif card" class:disabled={!gif.enabled}>
            <div class="round">
              {#if previews[gif.name]}
                <img src={previews[gif.name]} alt={gif.name} />
              {:else}
                <div class="spinner"></div>
              {/if}
            </div>
            <div class="gif-name" title={gif.name}>{gif.name}</div>
            <div class="gif-foot">
              <span class="hint">{formatBytes(gif.size)}</span>
              <button
                class="switch"
                class:on={gif.enabled}
                role="switch"
                aria-checked={gif.enabled}
                aria-label="Im Bildschirmschoner zeigen"
                title={gif.enabled ? "Aktiv im Bildschirmschoner" : "Deaktiviert"}
                disabled={busyName === gif.name}
                onclick={() => setEnabled(gif, !gif.enabled)}
              ><span></span></button>
            </div>
            {#if confirmDelete === gif.name}
              <div class="confirm">
                <button class="btn small ghost" onclick={() => (confirmDelete = null)}>Abbrechen</button>
                <button class="btn small danger" onclick={() => remove(gif)}>Löschen</button>
              </div>
            {:else}
              <button
                class="delete"
                title="Löschen"
                aria-label="Löschen"
                disabled={busyName === gif.name}
                onclick={() => (confirmDelete = gif.name)}
              >
                <Icon name="trash" size={14} />
              </button>
            {/if}
          </div>
        {/each}
      </div>
    {/if}
  {/if}

  {#if dragging && device.connected}
    <div class="drop-overlay">
      <div>
        <Icon name="upload" size={40} />
        <strong>Loslassen zum Hinzufügen</strong>
        <span>GIF, PNG, JPG oder WebP – wird automatisch auf 240 × 240 zugeschnitten</span>
      </div>
    </div>
  {/if}
</div>

<style>
  .empty {
    color: var(--muted);
    text-align: center;
    padding: 48px;
  }
  .round {
    position: relative;
    width: 120px;
    height: 120px;
    border-radius: 50%;
    overflow: hidden;
    background: #000;
    flex: none;
    display: grid;
    place-items: center;
    box-shadow:
      0 0 0 5px #1d2129,
      0 8px 20px rgba(0, 0, 0, 0.4);
  }
  .round img {
    width: 100%;
    height: 100%;
    object-fit: cover;
  }
  .round.busy img {
    opacity: 0.35;
  }
  .spinner {
    position: absolute;
    width: 28px;
    height: 28px;
    border-radius: 50%;
    border: 3px solid var(--panel-3);
    border-top-color: var(--accent);
    animation: spin 0.9s linear infinite;
  }

  /* ---------- Neu ---------- */
  .staging {
    margin-bottom: 26px;
    display: flex;
    flex-direction: column;
    gap: 6px;
  }
  .staging-head {
    display: flex;
    align-items: center;
    justify-content: space-between;
  }
  .staging-head .card-title {
    margin: 0;
  }
  .staged {
    display: flex;
    align-items: center;
    gap: 22px;
    padding: 14px 0;
  }
  .staged + .staged {
    border-top: 1px solid var(--border);
  }
  .staged .round {
    width: 96px;
    height: 96px;
  }
  .staged-body {
    flex: 1;
    min-width: 0;
    display: flex;
    flex-direction: column;
    gap: 6px;
  }
  .staged-row {
    display: flex;
    gap: 10px;
  }
  .name-input {
    flex: 1;
    min-width: 0;
  }
  .segmented {
    display: flex;
    padding: 3px;
    border-radius: var(--radius-sm);
    background: var(--bg);
    border: 1px solid var(--border-strong);
    flex: none;
  }
  .segmented button {
    border: none;
    background: transparent;
    padding: 0 12px;
    border-radius: 6px;
    color: var(--muted);
    cursor: pointer;
    font-size: 13px;
  }
  .segmented button.on {
    background: var(--panel-3);
    color: var(--text);
  }
  .staged-actions {
    display: flex;
    gap: 8px;
    flex: none;
  }
  .error {
    font-size: 12.5px;
    color: #ff8a8d;
  }
  .warn {
    font-size: 12.5px;
    color: var(--orange);
  }
  .progress {
    height: 6px;
    border-radius: 3px;
    background: var(--panel-3);
    overflow: hidden;
  }
  .progress div {
    height: 100%;
    background: var(--accent);
    transition: width 0.15s;
  }

  /* ---------- Liste ---------- */
  .list-head {
    display: flex;
    justify-content: space-between;
    align-items: baseline;
    margin-bottom: 14px;
    color: var(--muted);
    font-weight: 500;
  }
  .grid {
    display: grid;
    grid-template-columns: repeat(auto-fill, minmax(190px, 1fr));
    gap: 16px;
  }
  .gif {
    position: relative;
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 12px;
    padding: 22px 16px 14px;
    transition: opacity 0.2s, border-color 0.15s;
  }
  .gif:hover {
    border-color: var(--border-strong);
  }
  .gif.disabled .round {
    opacity: 0.35;
    filter: grayscale(0.7);
  }
  .gif-name {
    width: 100%;
    text-align: center;
    font-weight: 500;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }
  .gif-foot {
    width: 100%;
    display: flex;
    justify-content: space-between;
    align-items: center;
  }
  .delete {
    position: absolute;
    top: 10px;
    right: 10px;
    width: 30px;
    height: 30px;
    border-radius: 8px;
    border: none;
    background: transparent;
    color: var(--faint);
    cursor: pointer;
    display: grid;
    place-items: center;
    opacity: 0;
    transition: opacity 0.15s, background 0.15s, color 0.15s;
  }
  .gif:hover .delete {
    opacity: 1;
  }
  .delete:hover {
    background: var(--red-soft);
    color: #ff8a8d;
  }
  .confirm {
    position: absolute;
    inset: auto 10px 10px 10px;
    display: flex;
    gap: 6px;
    justify-content: center;
    padding: 8px;
    border-radius: var(--radius-sm);
    background: var(--panel-2);
    border: 1px solid var(--border-strong);
    box-shadow: var(--shadow);
  }
  .switch {
    width: 40px;
    height: 22px;
    border-radius: 11px;
    border: none;
    background: var(--panel-3);
    position: relative;
    cursor: pointer;
    transition: background 0.2s;
  }
  .switch span {
    position: absolute;
    top: 3px;
    left: 3px;
    width: 16px;
    height: 16px;
    border-radius: 50%;
    background: white;
    transition: transform 0.2s;
  }
  .switch.on {
    background: var(--green);
  }
  .switch.on span {
    transform: translateX(18px);
  }
  .dropzone {
    width: 100%;
    padding: 56px;
    border-radius: var(--radius);
    border: 2px dashed var(--border-strong);
    background: transparent;
    color: var(--muted);
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 10px;
    cursor: pointer;
    transition: border-color 0.15s, color 0.15s;
  }
  .dropzone:hover {
    border-color: var(--accent);
    color: var(--text);
  }
  .dropzone strong {
    color: var(--text);
    font-size: 15px;
  }
  .drop-overlay {
    position: fixed;
    inset: 0;
    left: 232px;
    background: rgba(14, 16, 20, 0.85);
    backdrop-filter: blur(4px);
    display: grid;
    place-items: center;
    z-index: 5;
    pointer-events: none;
  }
  .drop-overlay > div {
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 12px;
    padding: 48px 64px;
    border-radius: 20px;
    border: 2px dashed var(--accent);
    background: var(--accent-soft);
    color: #b9c8ff;
  }
  .drop-overlay strong {
    font-size: 18px;
    color: var(--text);
  }
  @keyframes spin {
    to {
      transform: rotate(360deg);
    }
  }
</style>
