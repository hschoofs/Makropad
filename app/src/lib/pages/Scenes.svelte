<script lang="ts">
  // Tiere & Hintergruende: Vorschau wie auf dem Display, auswaehlen, hochladen, loeschen
  import { base } from "$app/paths";
  import Icon from "$lib/components/Icon.svelte";
  import { device, errorText, type DeviceSettings } from "$lib/device.svelte";
  import { cachedPreview, formatBytes, loadPreview, prunePreviewCache } from "$lib/gifs";
  import {
    BACKGROUND_DIR,
    BACKGROUND_SIZE,
    PET_DEFAULT_POS,
    PET_DIR,
    PET_SIZE,
    backgroundMeta,
    deleteBackground,
    deletePet,
    foldersSupported,
    listBackgrounds,
    listPets,
    prepareBackground,
    preparePet,
    uploadBackground,
    uploadPet,
    type BackgroundMeta,
    type DeviceBackground,
    type DevicePet,
  } from "$lib/scenes";
  import { toasts } from "$lib/toast.svelte";

  /** Eingebauter Finn: Bilder in der App, schaut wie alle Tiere ohne "facing" nach rechts */
  const FINN: DevicePet = { id: "", name: "Finn", artLeft: false, anims: 0, bytes: 0, idle: null, missing: [] };
  const FINN_IDLE = `${base}/pets/finn-idle.gif`;
  /** Blickrichtung auf dem Display (config::PET_FACE_LEFT): Bilder mit anderer Richtung werden gespiegelt */
  const FACE_LEFT = true;
  /** Vorschau: Display-Durchmesser in CSS-Pixeln */
  const PREVIEW = 240;
  const SCALE = PREVIEW / BACKGROUND_SIZE;

  let settings = $state<DeviceSettings | null>(null);
  let pets = $state<DevicePet[]>([]);
  let backgrounds = $state<DeviceBackground[]>([]);
  let previews = $state<Record<string, string>>({});
  let metas = $state<Record<string, BackgroundMeta>>({});
  let loaded = $state(false);
  let loading = $state(false);
  let loadError = $state<string | null>(null);
  let confirmDelete = $state<string | null>(null);
  let busy = $state<string | null>(null);
  /** Laufender Upload: Text und Fortschritt 0..1 */
  let upload = $state<{ label: string; progress: number } | null>(null);

  let petInput: HTMLInputElement;
  let backgroundInput: HTMLInputElement;

  const supported = $derived(device.connected && foldersSupported());
  const allPets = $derived([FINN, ...pets]);
  const selectedPet = $derived(allPets.find((p) => p.id === (settings?.pet ?? "")) ?? FINN);
  const selectedBackground = $derived(
    backgrounds.find((b) => b.name.toLowerCase() === (settings?.background ?? "").toLowerCase()) ?? null,
  );
  const meta = $derived(
    selectedBackground ? (metas[selectedBackground.name] ?? null) : { petX: PET_DEFAULT_POS, petY: PET_DEFAULT_POS },
  );

  $effect(() => {
    if (supported && !loaded && !loading) load();
    if (!device.connected) loaded = false;
  });

  const petKey = (p: DevicePet) => `pet:${p.id}`;
  const bgKey = (b: DeviceBackground) => `bg:${b.name}`;

  function petImage(p: DevicePet): string | undefined {
    return p.id === "" ? FINN_IDLE : previews[petKey(p)];
  }

  function mirrored(p: DevicePet) {
    return p.artLeft !== FACE_LEFT;
  }

  async function load() {
    loading = true;
    loadError = null;
    try {
      const res = await device.request<{ settings: DeviceSettings }>("get_settings");
      settings = res.settings;
      pets = await listPets();
      backgrounds = await listBackgrounds();
      loaded = true;
      const files = [...pets.flatMap((p) => (p.idle ? [p.idle] : [])), ...backgrounds];
      prunePreviewCache(files.filter((f) => f.dir?.startsWith(PET_DIR)), PET_DIR).catch(() => {});
      prunePreviewCache(backgrounds, BACKGROUND_DIR).catch(() => {});
      // Erst die kleinen Tier-Bilder, dann die Hintergruende (gewaehlter zuerst)
      for (const p of pets) if (p.idle) preview(petKey(p), p.idle);
      const ordered = [...backgrounds].sort((a, b) => +(b === selectedBackground) - +(a === selectedBackground));
      for (const b of ordered) preview(bgKey(b), b, b.name);
    } catch (e) {
      loadError = errorText(e);
    } finally {
      loading = false;
    }
  }

  function preview(key: string, file: { name: string; size: number; dir?: string }, metaFor?: string) {
    const apply = async (url: string) => {
      previews[key] = url;
      if (metaFor) {
        const data = new Uint8Array(await (await fetch(url)).arrayBuffer());
        metas[metaFor] = backgroundMeta(data);
      }
    };
    const cached = cachedPreview(file);
    (cached ? apply(cached) : loadPreview(file).then(apply)).catch(() => {});
  }

  async function select(change: Partial<DeviceSettings>) {
    if (!settings) return;
    Object.assign(settings, change);
    try {
      const res = await device.request<{ settings: DeviceSettings }>("set_settings", { settings: change });
      settings = res.settings;
    } catch (e) {
      toasts.error(errorText(e));
    }
  }

  async function removePet(p: DevicePet) {
    confirmDelete = null;
    busy = petKey(p);
    try {
      await deletePet(p.id);
      toasts.success(`${p.name} gelöscht`);
      await load();
      device.refreshInfo().catch(() => {});
    } catch (e) {
      toasts.error(errorText(e));
    } finally {
      busy = null;
    }
  }

  async function removeBackground(b: DeviceBackground) {
    confirmDelete = null;
    busy = bgKey(b);
    try {
      await deleteBackground(b.name);
      toasts.success(`${b.name} gelöscht`);
      await load();
      device.refreshInfo().catch(() => {});
    } catch (e) {
      toasts.error(errorText(e));
    } finally {
      busy = null;
    }
  }

  async function onPetPicked() {
    const files = Array.from(petInput.files ?? []);
    petInput.value = "";
    if (!files.length || upload) return;
    try {
      const pet = await preparePet(files);
      const replaces = pets.some((p) => p.id === pet.id);
      upload = { label: `${replaces ? "Ersetze" : "Lade"} ${pet.name} (${pet.files.length} Dateien)`, progress: 0 };
      await uploadPet(pet, (sent, total) => upload && (upload.progress = sent / total));
      toasts.success(`${pet.name} ist auf dem Makropad`);
      await load();
      device.refreshInfo().catch(() => {});
    } catch (e) {
      toasts.error(errorText(e));
    } finally {
      upload = null;
    }
  }

  async function onBackgroundPicked() {
    const file = backgroundInput.files?.[0];
    backgroundInput.value = "";
    if (!file || upload) return;
    try {
      const bg = await prepareBackground(file);
      upload = { label: `Lade ${bg.name}`, progress: 0 };
      await uploadBackground(bg, (sent, total) => upload && (upload.progress = sent / total));
      toasts.success(`${bg.name} ist auf dem Makropad`);
      await load();
      device.refreshInfo().catch(() => {});
    } catch (e) {
      toasts.error(errorText(e));
    } finally {
      upload = null;
    }
  }
</script>

<input bind:this={petInput} type="file" webkitdirectory hidden onchange={onPetPicked} />
<input bind:this={backgroundInput} type="file" accept=".gif" hidden onchange={onBackgroundPicked} />

<div class="page">
  <div class="page-header">
    <div>
      <h1>Tiere & Hintergründe</h1>
      <p>Was im Haustier-Modus auf dem Display zu sehen ist. Klicken wählt aus.</p>
    </div>
    <div class="header-actions">
      <button class="btn" onclick={() => petInput.click()} disabled={!supported || !!upload}>+ Tier</button>
      <button class="btn primary" onclick={() => backgroundInput.click()} disabled={!supported || !!upload}>
        + Hintergrund
      </button>
    </div>
  </div>

  {#if !device.connected}
    <div class="card empty">Verbinde das Makropad per USB, um Tiere und Hintergründe zu verwalten.</div>
  {:else if !foldersSupported()}
    <div class="card empty">
      Diese Firmware kann Tiere und Hintergründe noch nicht über die App verwalten. Bitte zuerst die Firmware
      aktualisieren (Übersicht → Firmware).
    </div>
  {:else if loadError}
    <div class="card empty">
      {loadError}
      <button class="btn small" onclick={load}>Erneut versuchen</button>
    </div>
  {:else}
    <div class="layout">
      <aside class="preview-col">
        <div class="bezel">
          <div class="display" style:width="{PREVIEW}px" style:height="{PREVIEW}px">
            {#if selectedBackground && previews[bgKey(selectedBackground)]}
              <img class="bg" src={previews[bgKey(selectedBackground)]} alt="" />
            {/if}
            {#if meta && petImage(selectedPet)}
              <img
                class="pet"
                class:mirrored={mirrored(selectedPet)}
                src={petImage(selectedPet)}
                alt=""
                style:left="{meta.petX * SCALE}px"
                style:top="{meta.petY * SCALE}px"
                style:width="{PET_SIZE * SCALE}px"
              />
            {/if}
          </div>
        </div>
        <div class="caption">
          <strong>{selectedPet.name}</strong>
          <span class="hint">{selectedBackground ? selectedBackground.name.replace(/\.gif$/i, "") : "ohne Hintergrund"}</span>
        </div>
        {#if settings && settings.saver_content !== "cat"}
          <p class="hint center">Das Gerät ist im GIF-Modus; umstellen unter Einstellungen → Modus.</p>
        {/if}
      </aside>

      <div class="lists">
        {#if upload}
          <div class="card upload">
            <span>{upload.label} … {Math.round(upload.progress * 100)} %</span>
            <div class="progress"><div style:width="{upload.progress * 100}%"></div></div>
          </div>
        {/if}

        <section>
          <div class="section-head">
            <h2>Tiere</h2>
            <span class="hint">Ordner mit pet.json und Animationen (z. B. assets/pets/kim)</span>
          </div>
          <div class="grid">
            {#each allPets as p (p.id)}
              <div class="tile card" class:selected={p === selectedPet}>
                <button class="pick" onclick={() => select({ pet: p.id })} disabled={busy === petKey(p)}>
                  <div class="thumb">
                    {#if petImage(p)}
                      <img src={petImage(p)} alt="" class:mirrored={mirrored(p)} />
                    {:else}
                      <div class="spinner"></div>
                    {/if}
                  </div>
                  <span class="tile-name">{p.name}</span>
                  <span class="hint">
                    {p.id === "" ? "eingebaut" : `${p.anims} Animationen · ${formatBytes(p.bytes)}`}
                  </span>
                  {#if p.missing.length}
                    <span class="warn">Fehlt: {p.missing.join(", ")}</span>
                  {/if}
                </button>
                {#if p.id !== ""}
                  {#if confirmDelete === petKey(p)}
                    <div class="confirm">
                      <button class="btn small ghost" onclick={() => (confirmDelete = null)}>Behalten</button>
                      <button class="btn small danger" onclick={() => removePet(p)}>Löschen</button>
                    </div>
                  {:else}
                    <button class="remove" title="Löschen" onclick={() => (confirmDelete = petKey(p))}>
                      <Icon name="trash" size={14} />
                    </button>
                  {/if}
                {/if}
              </div>
            {/each}
          </div>
        </section>

        <section>
          <div class="section-head">
            <h2>Hintergründe</h2>
            <span class="hint">GIF mit 80 × 80 Pixeln (tools/make_background.py)</span>
          </div>
          <div class="grid">
            <div class="tile card" class:selected={!selectedBackground}>
              <button class="pick" onclick={() => select({ background: "" })}>
                <div class="thumb none"></div>
                <span class="tile-name">Keiner</span>
                <span class="hint">schwarz</span>
              </button>
            </div>
            {#each backgrounds as b (b.name)}
              <div class="tile card" class:selected={b === selectedBackground}>
                <button class="pick" onclick={() => select({ background: b.name })} disabled={busy === bgKey(b)}>
                  <div class="thumb bg-thumb">
                    {#if previews[bgKey(b)]}
                      <img src={previews[bgKey(b)]} alt="" />
                    {:else}
                      <div class="spinner"></div>
                    {/if}
                  </div>
                  <span class="tile-name">{b.name.replace(/\.gif$/i, "")}</span>
                  <span class="hint">{formatBytes(b.size)}</span>
                </button>
                {#if confirmDelete === bgKey(b)}
                  <div class="confirm">
                    <button class="btn small ghost" onclick={() => (confirmDelete = null)}>Behalten</button>
                    <button class="btn small danger" onclick={() => removeBackground(b)}>Löschen</button>
                  </div>
                {:else}
                  <button class="remove" title="Löschen" onclick={() => (confirmDelete = bgKey(b))}>
                    <Icon name="trash" size={14} />
                  </button>
                {/if}
              </div>
            {/each}
          </div>
        </section>
      </div>
    </div>
  {/if}
</div>

<style>
  .header-actions {
    display: flex;
    gap: 8px;
  }
  .empty {
    display: flex;
    align-items: center;
    gap: 14px;
    color: var(--muted);
  }
  .layout {
    display: grid;
    grid-template-columns: 300px 1fr;
    gap: 28px;
    align-items: start;
  }
  .preview-col {
    position: sticky;
    top: 0;
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 12px;
  }
  .bezel {
    padding: 14px;
    border-radius: 50%;
    background: #111;
    box-shadow: inset 0 0 0 2px #2a2a2a, 0 10px 30px rgba(0, 0, 0, 0.35);
  }
  .display {
    position: relative;
    border-radius: 50%;
    overflow: hidden;
    background: #000;
  }
  .display img {
    position: absolute;
    image-rendering: pixelated;
  }
  .bg {
    inset: 0;
    width: 100%;
    height: 100%;
  }
  .mirrored {
    transform: scaleX(-1);
  }
  .caption {
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 2px;
  }
  .center {
    text-align: center;
  }
  .lists {
    display: flex;
    flex-direction: column;
    gap: 26px;
    min-width: 0;
  }
  .section-head {
    display: flex;
    align-items: baseline;
    gap: 12px;
    margin-bottom: 12px;
  }
  .section-head h2 {
    font-family: var(--font-display);
    font-size: 18px;
    font-weight: 500;
  }
  .grid {
    display: grid;
    grid-template-columns: repeat(auto-fill, minmax(150px, 1fr));
    gap: 14px;
  }
  .tile {
    position: relative;
    padding: 0;
    transition: border-color 0.15s;
  }
  .tile.selected {
    border-color: var(--accent);
    box-shadow: 0 0 0 1px var(--accent);
  }
  .pick {
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 4px;
    width: 100%;
    padding: 14px 12px;
    border: none;
    background: none;
    color: inherit;
    cursor: pointer;
    text-align: center;
  }
  .thumb {
    width: 96px;
    height: 96px;
    display: grid;
    place-items: center;
    margin-bottom: 6px;
    border-radius: var(--radius-sm);
    background: var(--panel-2);
    overflow: hidden;
  }
  .thumb img {
    width: 96px;
    height: 96px;
    image-rendering: pixelated;
  }
  .bg-thumb,
  .none {
    border-radius: 50%;
  }
  .none {
    background: #000;
  }
  .tile-name {
    font-weight: 500;
  }
  .warn {
    font-size: 12px;
    color: #ffb35c;
  }
  .remove {
    position: absolute;
    top: 8px;
    right: 8px;
    display: grid;
    place-items: center;
    width: 26px;
    height: 26px;
    border-radius: 50%;
    border: none;
    background: var(--panel-3);
    color: var(--muted);
    cursor: pointer;
    opacity: 0;
    transition: opacity 0.15s;
  }
  .tile:hover .remove,
  .remove:focus-visible {
    opacity: 1;
  }
  .remove:hover {
    color: var(--red);
  }
  .confirm {
    display: flex;
    justify-content: center;
    gap: 6px;
    padding: 0 10px 12px;
  }
  .upload {
    display: flex;
    flex-direction: column;
    gap: 10px;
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
    transition: width 0.2s;
  }
  .spinner {
    width: 22px;
    height: 22px;
    border-radius: 50%;
    border: 3px solid var(--panel-3);
    border-top-color: var(--accent);
    animation: spin 1s linear infinite;
  }
  @keyframes spin {
    to {
      transform: rotate(360deg);
    }
  }
</style>
