<script lang="ts">
  import Icon from "$lib/components/Icon.svelte";
  import { device, errorText, type ButtonRow, type DeviceSettings, type Macro } from "$lib/device.svelte";
  import { runningOnMac } from "$lib/hid";
  import { toasts } from "$lib/toast.svelte";

  let settings = $state<DeviceSettings | null>(null);
  let macroNames = $state<string[]>([]); // fuer die Knopf-Belegung
  let loading = $state(false);
  let status = $state<"" | "saving" | "saved">("");
  let pending: Partial<DeviceSettings> = {};
  let timer: ReturnType<typeof setTimeout> | undefined;
  let savedTimer: ReturnType<typeof setTimeout> | undefined;

  $effect(() => {
    if (device.connected && !settings && !loading) load();
    if (!device.connected) settings = null;
  });

  async function load() {
    loading = true;
    try {
      const res = await device.request<{ settings: DeviceSettings }>("get_settings");
      settings = res.settings;
      if (res.settings.buttons || res.settings.keys) {
        const mac = await device.request<{ macros: Macro[] }>("get_macros");
        macroNames = mac.macros.map((m) => m.name);
      }
    } catch (e) {
      toasts.error(errorText(e));
    } finally {
      loading = false;
    }
  }

  // Aenderungen sammeln und kurz verzoegert senden (Schieberegler liefern viele Werte)
  function change<K extends keyof DeviceSettings>(key: K, value: DeviceSettings[K]) {
    if (!settings) return;
    settings[key] = value;
    pending[key] = value;
    status = "saving";
    clearTimeout(timer);
    timer = setTimeout(flush, 120);
  }

  async function flush() {
    const values = pending;
    pending = {};
    try {
      await device.request("set_settings", { settings: values });
      if (Object.keys(pending).length === 0) {
        status = "saved";
        clearTimeout(savedTimer);
        savedTimer = setTimeout(() => (status = ""), 1500);
      }
    } catch (e) {
      status = "";
      toasts.error(errorText(e));
    }
  }

  // ---------- LEDs und Farben ----------
  const MODE_NAMES = ["Lautstärke", "Scrollen", "Zoom"];
  const DEFAULT_COLORS = { mode_colors: [0x2ebd59, 0x8e4ec6, 0xf76b15], mute_color: 0xe5484d, macro_color: 0x3e63dd };
  const AMBIENT_TEXTS = ["Aus", "Schwach", "Mittel", "Hell"];
  const IDLE_TEXTS = ["Aus", "Gedimmt", "Atmen", "Kreisen"];

  // Aeltere Firmware kennt die LED-Einstellungen noch nicht
  const hasLedConfig = $derived(!!settings && Array.isArray(settings.mode_colors));

  function hex(color: number) {
    return "#" + color.toString(16).padStart(6, "0");
  }

  function fromHex(text: string) {
    return parseInt(text.slice(1), 16);
  }

  function setModeColor(index: number, color: number) {
    if (!settings) return;
    const colors = [...settings.mode_colors];
    colors[index] = color;
    change("mode_colors", colors);
  }

  function resetColors() {
    change("mode_colors", [...DEFAULT_COLORS.mode_colors]);
    change("mute_color", DEFAULT_COLORS.mute_color);
    change("macro_color", DEFAULT_COLORS.macro_color);
  }

  const colorsAreDefault = $derived(
    !!settings &&
      hasLedConfig &&
      settings.mode_colors.every((c, i) => c === DEFAULT_COLORS.mode_colors[i]) &&
      settings.mute_color === DEFAULT_COLORS.mute_color &&
      settings.macro_color === DEFAULT_COLORS.macro_color,
  );

  // Name des gewaehlten Tiers fuer die Hinweise
  const petName = $derived(settings?.pet_options?.find((o) => o.id === settings?.pet)?.name ?? "Finn");

  // ---------- System ----------
  const appOs = runningOnMac() ? "mac" : "windows";
  const OS_NAMES = { windows: "Windows", mac: "macOS" } as const;

  // ---------- Encoder-Knopf ----------
  const PRESSES: { key: keyof ButtonRow; name: string }[] = [
    { key: "click", name: "Klick" },
    { key: "double", name: "Doppelklick" },
    { key: "long", name: "Lang drücken" },
  ];

  function setButton(mode: number, press: keyof ButtonRow, id: string) {
    if (!settings?.buttons) return;
    const rows = settings.buttons.map((r) => ({ ...r }));
    rows[mode][press] = id;
    change("buttons", rows);
  }

  function setKey(key: number, press: keyof ButtonRow, id: string) {
    if (!settings?.keys) return;
    const rows = settings.keys.map((r) => ({ ...r }));
    rows[key][press] = id;
    change("keys", rows);
  }

  // Belegtes Makro, das es nicht mehr gibt
  function missingMacro(id: string) {
    return id.startsWith("macro:") && +id.slice(6) >= macroNames.length;
  }

  function secondsText(ms: number) {
    return `${(ms / 1000).toLocaleString("de-DE")} s`;
  }

  function durationText(seconds: number) {
    if (seconds === 0) return "Aus";
    if (seconds < 60) return `${seconds} Sekunden`;
    const minutes = seconds / 60;
    if (minutes >= 60 && minutes % 60 === 0) return minutes === 60 ? "1 Stunde" : `${minutes / 60} Stunden`;
    return minutes === 1 ? "1 Minute" : `${minutes} Minuten`;
  }
</script>

<div class="page">
  <div class="page-header">
    <div>
      <h1>Einstellungen</h1>
      <p>Änderungen wirken sofort und werden auf dem Makropad gespeichert.</p>
    </div>
    <span class="save-state" class:visible={status !== ""}>
      {status === "saving" ? "Speichere …" : "✓ Gespeichert"}
    </span>
  </div>

  {#if !device.connected}
    <div class="card empty">Verbinde das Makropad per USB, um die Einstellungen zu ändern.</div>
  {:else if !settings}
    <div class="card empty">Lade Einstellungen …</div>
  {:else}
    <div class="grid">
      <section class="card">
        <div class="card-title">Display</div>
        <div class="row">
          <div class="row-icon"><Icon name="image" size={18} /></div>
          <div class="row-text">
            <span class="row-name">Helligkeit</span>
            <span class="hint">Display-Beleuchtung</span>
          </div>
          <div class="slider">
            <input
              type="range"
              min={settings.brightness_min}
              max="100"
              value={settings.brightness}
              oninput={(e) => change("brightness", +e.currentTarget.value)}
            />
            <span class="value">{settings.brightness} %</span>
          </div>
        </div>
        <div class="row">
          <div class="row-icon"><Icon name="power" size={18} /></div>
          <div class="row-text">
            <span class="row-name">Standby nach</span>
            <span class="hint">
              Ohne Bedienung: {settings.saver_content === "gifs" ? "" : `${petName} schläft ein, `}Display {settings.sleep_dim ? "gedimmt" : "aus"}, LEDs wie unter „Im Standby“ beim LED-Ring
            </span>
          </div>
          <select class="input select" value={settings.sleep_s} onchange={(e) => change("sleep_s", +e.currentTarget.value)}>
            {#each settings.sleep_options_s as s (s)}
              <option value={s}>{durationText(s)}</option>
            {/each}
          </select>
        </div>
        {#if settings.sleep_dim !== undefined && settings.sleep_s !== 0}
          <div class="row">
            <div class="row-icon"><Icon name="eye_close" size={18} /></div>
            <div class="row-text">
              <span class="row-name">Im Standby</span>
              <span class="hint">Gedimmt: das schlafende Haustier bzw. das GIF bleibt schwach sichtbar</span>
            </div>
            <div class="segmented" role="group" aria-label="Im Standby">
              <button class:on={!settings.sleep_dim} onclick={() => change("sleep_dim", false)}>Aus</button>
              <button class:on={settings.sleep_dim} onclick={() => change("sleep_dim", true)}>Gedimmt</button>
            </div>
          </div>
        {/if}
      </section>

      <section class="card">
        <div class="card-title">Modus</div>
        {#if settings.saver_content}
          <div class="row">
            <div class="row-icon"><Icon name="home" size={18} /></div>
            <div class="row-text">
              <span class="row-name">Modus</span>
              <span class="hint">
                {settings.saver_content === "cat"
                  ? `${petName} ist immer zu sehen, auch beim Bedienen; Tippen streichelt, lang drücken füttert`
                  : "GIFs als Bildschirmschoner (ohne GIFs auf dem Gerät: Ringe)"}
              </span>
            </div>
            <div class="segmented" role="group" aria-label="Modus">
              <button class:on={settings.saver_content === "cat"} onclick={() => change("saver_content", "cat")}>Haustier</button>
              <button class:on={settings.saver_content === "gifs"} onclick={() => change("saver_content", "gifs")}>GIFs</button>
            </div>
          </div>
        {/if}
        {#if settings.saver_content === "cat" && settings.pet_options}
          <div class="row">
            <div class="row-icon"><Icon name="home" size={18} /></div>
            <div class="row-text">
              <span class="row-name">Haustier</span>
              <span class="hint">
                Finn ist eingebaut; weitere Tiere liegen auf dem Laufwerk im Ordner <code>pets</code> (ein Unterordner pro
                Tier)
              </span>
            </div>
            <select class="input select" value={settings.pet ?? ""} onchange={(e) => change("pet", e.currentTarget.value)}>
              {#each settings.pet_options as o (o.id)}
                <option value={o.id}>{o.name}</option>
              {/each}
              {#if settings.pet && !settings.pet_options.some((o) => o.id === settings?.pet)}
                <option value={settings.pet}>{settings.pet} (fehlt)</option>
              {/if}
            </select>
          </div>
          {#if settings.pet_swap_options_s && settings.pet_options.filter((o) => o.id === "" || o.name !== "Finn").length > 1}
            <div class="row">
              <div class="row-icon"><Icon name="shuffle" size={18} /></div>
              <div class="row-text">
                <span class="row-name">Tier wechseln</span>
                <span class="hint">
                  Nach dieser Zeit läuft das Tier aus dem Bild und das nächste kommt herein (wenn es gerade nichts tut); im Schlaf wechselt es ohne Übergang
                </span>
              </div>
              <select
                class="input select"
                value={settings.pet_swap_s ?? 0}
                onchange={(e) => change("pet_swap_s", +e.currentTarget.value)}
              >
                {#each settings.pet_swap_options_s as s (s)}
                  <option value={s}>{durationText(s)}</option>
                {/each}
              </select>
            </div>
          {/if}
        {/if}
        {#if settings.saver_content === "cat" && settings.pet_mood_text !== undefined}
          <div class="row">
            <div class="row-icon"><Icon name="ok" size={16} /></div>
            <div class="row-text">
              <span class="row-name">Laune</span>
              <span class="hint">
                Steigt durch Streicheln, Füttern und Benutzung. Leckerlis gibt es fürs Drehen (eins pro 100 Schritte,
                Knopf-Aktionen zählen mit).
              </span>
            </div>
            <span class="status">
              {settings.pet_mood_text} · {settings.pet_treats} {settings.pet_treats === 1 ? "Leckerli" : "Leckerlis"}
            </span>
          </div>
        {/if}
        {#if settings.saver_content === "gifs"}
          <div class="row">
            <div class="row-icon"><Icon name="play" size={16} /></div>
            <div class="row-text">
              <span class="row-name">Schoner nach</span>
              <span class="hint">Ohne Bedienung startet der GIF-Schoner (vor dem Standby)</span>
            </div>
            <select
              class="input select"
              value={settings.screensaver_s}
              onchange={(e) => change("screensaver_s", +e.currentTarget.value)}
            >
              {#each settings.screensaver_options_s as s (s)}
                <option value={s}>{durationText(s)}</option>
              {/each}
            </select>
          </div>
        {/if}
      </section>

      <section class="card">
        <div class="card-title">LED-Ring</div>
        <div class="row">
          <div class="row-icon"><Icon name="charge" size={18} /></div>
          <div class="row-text">
            <span class="row-name">Helligkeit</span>
            <span class="hint">0 % schaltet die LEDs aus</span>
          </div>
          <div class="slider">
            <input
              type="range"
              min="0"
              max="100"
              value={settings.leds}
              oninput={(e) => change("leds", +e.currentTarget.value)}
            />
            <span class="value">{settings.leds === 0 ? "Aus" : `${settings.leds} %`}</span>
          </div>
        </div>
        {#if hasLedConfig}
          <div class="row wrap">
            <div class="row-icon"><Icon name="tint" size={18} /></div>
            <div class="row-text">
              <span class="row-name">Farbe</span>
              <span class="hint">
                {settings.led_fixed ? "Eine Farbe für alle Modi" : "Farbe des jeweiligen Modus (siehe Farben)"}
              </span>
            </div>
            <div class="segmented" role="group" aria-label="LED-Farbe">
              <button class:on={!settings.led_fixed} onclick={() => change("led_fixed", false)}>Modusfarben</button>
              <button class:on={settings.led_fixed} onclick={() => change("led_fixed", true)}>Eine Farbe</button>
            </div>
            {#if settings.led_fixed}
              <div class="swatches">
                {#each settings.led_palette as color (color)}
                  <button
                    class="swatch"
                    class:on={settings.led_color === color}
                    style:background={hex(color)}
                    aria-label={hex(color)}
                    onclick={() => change("led_color", color)}
                  ></button>
                {/each}
                <label class="swatch custom" class:on={!settings.led_palette.includes(settings.led_color)} title="Eigene Farbe">
                  <input
                    type="color"
                    value={hex(settings.led_color)}
                    oninput={(e) => change("led_color", fromHex(e.currentTarget.value))}
                  />
                  <span style:background={settings.led_palette.includes(settings.led_color) ? "" : hex(settings.led_color)}>+</span>
                </label>
              </div>
            {/if}
          </div>
          <div class="row">
            <div class="row-icon"><Icon name="loop" size={16} /></div>
            <div class="row-text">
              <span class="row-name">Aufleuchten</span>
              <span class="hint">So lange leuchten die LEDs beim Drehen und Klicken nach</span>
            </div>
            <select
              class="input select"
              value={settings.led_flash_ms}
              onchange={(e) => change("led_flash_ms", +e.currentTarget.value)}
            >
              {#each settings.led_flash_options_ms as ms (ms)}
                <option value={ms}>{secondsText(ms)}</option>
              {/each}
            </select>
          </div>
          <div class="row">
            <div class="row-icon"><Icon name="eye_open" size={18} /></div>
            <div class="row-text">
              <span class="row-name">Grundlicht</span>
              <span class="hint">
                Leuchtet dauerhaft in der LED-Farbe, {settings.saver_content === "gifs" ? "bis Schoner oder Standby" : `solange ${petName} wach ist`}
              </span>
            </div>
            <div class="segmented" role="group" aria-label="Grundlicht">
              {#each AMBIENT_TEXTS as text, i (text)}
                <button class:on={settings.led_ambient === i} onclick={() => change("led_ambient", i)}>{text}</button>
              {/each}
            </div>
          </div>
          <div class="row">
            <div class="row-icon"><Icon name="shuffle" size={18} /></div>
            <div class="row-text">
              <span class="row-name">Im Standby</span>
              <span class="hint">
                {settings.saver_content === "gifs" ? "Im Schoner und im Standby" : `Während ${petName} schläft`}; „Gedimmt“ ist nie heller als das Grundlicht
              </span>
            </div>
            <div class="segmented" role="group" aria-label="LEDs im Standby">
              {#each IDLE_TEXTS as text, i (text)}
                <button class:on={settings.led_idle === i} onclick={() => change("led_idle", i)}>{text}</button>
              {/each}
            </div>
          </div>
        {/if}
      </section>

      {#if hasLedConfig}
        <section class="card">
          <div class="card-head">
            <div class="card-title">Farben</div>
            <button class="btn small ghost" onclick={resetColors} disabled={colorsAreDefault}>Standard</button>
          </div>
          <p class="hint card-intro">Gelten für das Display und – bei „Modusfarben“ – für die LEDs.</p>
          <div class="colors">
            {#each MODE_NAMES as name, i (name)}
              <label class="color-item">
                <input
                  type="color"
                  value={hex(settings.mode_colors[i])}
                  oninput={(e) => setModeColor(i, fromHex(e.currentTarget.value))}
                />
                <span class="color-dot" style:background={hex(settings.mode_colors[i])}></span>
                <span>{name}</span>
              </label>
            {/each}
            <label class="color-item">
              <input type="color" value={hex(settings.mute_color)} oninput={(e) => change("mute_color", fromHex(e.currentTarget.value))} />
              <span class="color-dot" style:background={hex(settings.mute_color)}></span>
              <span>Stumm</span>
            </label>
            <label class="color-item">
              <input type="color" value={hex(settings.macro_color)} oninput={(e) => change("macro_color", fromHex(e.currentTarget.value))} />
              <span class="color-dot" style:background={hex(settings.macro_color)}></span>
              <span>Makros</span>
            </label>
          </div>
        </section>
      {/if}

      {#snippet actionSelect(label: string, value: string, onpick: (id: string) => void)}
        <select class="input select" aria-label={label} {value} onchange={(e) => onpick(e.currentTarget.value)}>
          {#each settings?.button_actions ?? [] as a (a.id)}<option value={a.id}>{a.name}</option>{/each}
          {#if macroNames.length}
            <optgroup label="Makros">
              {#each macroNames as name, i (i)}<option value="macro:{i}">{name}</option>{/each}
            </optgroup>
          {/if}
          {#if missingMacro(value)}<option {value}>Makro fehlt</option>{/if}
        </select>
      {/snippet}

      <section class="card">
        <div class="card-title">Bedienung</div>
        {#if settings.host_os}
          <div class="row">
            <div class="row-icon"><Icon name="keyboard" size={16} /></div>
            <div class="row-text">
              <span class="row-name">System</span>
              <span class="hint">
                {settings.host_os === "mac"
                  ? "Makros senden ihr Mac-Kürzel, Zoom mit Cmd, „Mikro stumm“ = Cmd+Umschalt+M (Teams)"
                  : "Makros senden ihr Windows-Kürzel, Zoom mit Strg, „Mikro stumm“ = Win+Alt+K"}
              </span>
              {#if settings.host_os !== appOs}
                <span class="hint os-warning">
                  Die App läuft gerade unter {OS_NAMES[appOs]}, das Makropad ist auf {OS_NAMES[settings.host_os]}
                  eingestellt.
                </span>
              {/if}
            </div>
            <div class="segmented" role="group" aria-label="System">
              <button class:on={settings.host_os === "windows"} onclick={() => change("host_os", "windows")}>Windows</button>
              <button class:on={settings.host_os === "mac"} onclick={() => change("host_os", "mac")}>macOS</button>
            </div>
          </div>
        {/if}
        {#if settings.buttons && settings.button_actions}
          <div class="row wrap">
            <div class="row-icon"><Icon name="ok" size={16} /></div>
            <div class="row-text">
              <span class="row-name">Encoder-Knopf</span>
              <span class="hint">
                Was der Knopf im jeweiligen Modus tut. Am Gerät unter Einstellungen → Bedienung (für den Modus, in dem
                du gerade bist).
              </span>
            </div>
            <div class="button-grid">
              <span></span>
              {#each PRESSES as p (p.key)}<span class="hint col-head">{p.name}</span>{/each}
              {#each settings.buttons as row, m (m)}
                <span class="mode-name">
                  <span class="mode-dot" style="background: {hex(settings.mode_colors?.[m] ?? 0x888888)}"></span>
                  {MODE_NAMES[m]}
                </span>
                {#each PRESSES as p (p.key)}
                  {@render actionSelect(`${MODE_NAMES[m]}: ${p.name}`, row[p.key], (id) => setButton(m, p.key, id))}
                {/each}
              {/each}
            </div>
            <span class="hint grid-note">
              {#if settings.host_os === "mac"}
                „Mikro stumm“ sendet Cmd+Umschalt+M: damit schaltet Teams das Mikrofon stumm.
              {:else}
                „Mikro stumm“ sendet Win+Alt+K: Windows 11 schaltet damit das Mikrofon in Anrufen stumm (Teams &amp; Co.).
              {/if}
              Für andere Programme ein Makro mit deren Tastenkürzel anlegen und hier auswählen.
            </span>
          </div>
        {/if}
        {#if settings.keys && settings.button_actions}
          <div class="row wrap">
            <div class="row-icon"><Icon name="keyboard" size={16} /></div>
            <div class="row-text">
              <span class="row-name">Externe Tasten</span>
              <span class="hint">
                Zwei Taster am I2C-Stecker (Taste 1 an SDA, Taste 2 an SCL, jeweils gegen GND). Gilt in allen Modi.
                Ist kein Doppelklick belegt, reagiert die Taste ohne Wartezeit. Am Gerät unter Einstellungen → Tasten.
              </span>
            </div>
            <div class="button-grid">
              <span></span>
              {#each PRESSES as p (p.key)}<span class="hint col-head">{p.name}</span>{/each}
              {#each settings.keys as row, k (k)}
                <span class="mode-name">Taste {k + 1}</span>
                {#each PRESSES as p (p.key)}
                  {@render actionSelect(`Taste ${k + 1}: ${p.name}`, row[p.key], (id) => setKey(k, p.key, id))}
                {/each}
              {/each}
            </div>
          </div>
        {/if}
        <div class="row">
          <div class="row-icon"><Icon name="down" size={16} /></div>
          <div class="row-text">
            <span class="row-name">Scrollrichtung umkehren</span>
            <span class="hint">
              {settings.scroll_reverse ? "Rechts drehen = hoch scrollen" : "Rechts drehen = runter scrollen"}
            </span>
          </div>
          <button
            class="switch"
            class:on={settings.scroll_reverse}
            role="switch"
            aria-checked={settings.scroll_reverse}
            aria-label="Scrollrichtung umkehren"
            onclick={() => settings && change("scroll_reverse", !settings.scroll_reverse)}
          ><span></span></button>
        </div>
      </section>
    </div>
  {/if}
</div>

<style>
  .empty {
    color: var(--muted);
    text-align: center;
    padding: 48px;
  }
  .save-state {
    font-size: 13px;
    color: var(--green);
    opacity: 0;
    transition: opacity 0.2s;
  }
  .save-state.visible {
    opacity: 1;
  }
  .grid {
    display: grid;
    gap: 18px;
    max-width: 820px;
  }
  .row {
    display: flex;
    align-items: center;
    gap: 14px;
    padding: 12px 0;
  }
  .row + .row {
    border-top: 1px solid var(--border);
  }
  .row-icon {
    width: 38px;
    height: 38px;
    border-radius: 10px;
    background: var(--panel-2);
    display: grid;
    place-items: center;
    color: var(--muted);
    flex: none;
  }
  .row-text {
    flex: 1;
    display: flex;
    flex-direction: column;
    min-width: 0;
  }
  .row-name {
    font-weight: 500;
  }
  .slider {
    display: flex;
    align-items: center;
    gap: 14px;
    width: 320px;
  }
  .value {
    width: 46px;
    text-align: right;
    font-variant-numeric: tabular-nums;
    color: var(--muted);
  }
  input[type="range"] {
    flex: 1;
    appearance: none;
    height: 6px;
    border-radius: 3px;
    background: var(--panel-3);
    outline: none;
    cursor: pointer;
  }
  input[type="range"]::-webkit-slider-thumb {
    appearance: none;
    width: 18px;
    height: 18px;
    border-radius: 50%;
    background: white;
    border: 4px solid var(--accent);
    box-shadow: 0 2px 6px rgba(0, 0, 0, 0.4);
  }
  .select {
    width: 180px;
    cursor: pointer;
  }
  .switch {
    width: 46px;
    height: 26px;
    border-radius: 13px;
    border: none;
    background: var(--panel-3);
    position: relative;
    cursor: pointer;
    transition: background 0.2s;
    flex: none;
  }
  .switch span {
    position: absolute;
    top: 3px;
    left: 3px;
    width: 20px;
    height: 20px;
    border-radius: 50%;
    background: white;
    transition: transform 0.2s;
  }
  .switch.on {
    background: var(--green);
  }
  .switch.on span {
    transform: translateX(20px);
  }
  .row.wrap {
    flex-wrap: wrap;
  }
  .os-warning {
    color: var(--orange);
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
    height: 30px;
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
  .swatches {
    display: flex;
    flex-wrap: wrap;
    gap: 10px;
    width: 100%;
    padding-left: 52px;
  }
  .swatch {
    position: relative;
    width: 30px;
    height: 30px;
    border-radius: 50%;
    border: none;
    cursor: pointer;
    box-shadow: 0 0 0 2px var(--panel);
    transition: box-shadow 0.15s;
  }
  .swatch.on {
    box-shadow:
      0 0 0 2px var(--panel),
      0 0 0 4px var(--text);
  }
  .swatch.custom {
    display: grid;
    place-items: center;
    background: var(--panel-3);
    overflow: hidden;
  }
  .swatch.custom span {
    width: 100%;
    height: 100%;
    display: grid;
    place-items: center;
    color: var(--muted);
    font-size: 18px;
    border-radius: 50%;
  }
  .status {
    color: var(--muted);
    white-space: nowrap;
  }
  .button-grid {
    width: 100%;
    padding-left: 52px;
    display: grid;
    grid-template-columns: 110px repeat(3, minmax(0, 1fr));
    gap: 8px 10px;
    align-items: center;
  }
  .button-grid .select {
    width: 100%;
  }
  .col-head {
    padding-left: 2px;
  }
  .mode-name {
    display: flex;
    align-items: center;
    gap: 8px;
    font-size: 13.5px;
  }
  .mode-dot {
    width: 10px;
    height: 10px;
    border-radius: 50%;
    flex: none;
  }
  .grid-note {
    padding-left: 52px;
  }
  .card-head {
    display: flex;
    align-items: center;
    justify-content: space-between;
  }
  .card-intro {
    margin: 4px 0 14px;
  }
  .colors {
    display: grid;
    grid-template-columns: repeat(auto-fill, minmax(140px, 1fr));
    gap: 10px;
  }
  .color-item {
    position: relative;
    display: flex;
    align-items: center;
    gap: 10px;
    padding: 10px 12px;
    border-radius: var(--radius-sm);
    background: var(--panel-2);
    border: 1px solid var(--border);
    cursor: pointer;
  }
  .color-item:hover {
    border-color: var(--border-strong);
  }
  .color-dot {
    width: 22px;
    height: 22px;
    border-radius: 50%;
    flex: none;
  }
  /* Farbwaehler des Systems; unsichtbar ueber dem Element, damit ein Klick ihn oeffnet */
  input[type="color"] {
    position: absolute;
    inset: 0;
    width: 100%;
    height: 100%;
    opacity: 0;
    cursor: pointer;
    border: none;
    padding: 0;
  }
</style>
