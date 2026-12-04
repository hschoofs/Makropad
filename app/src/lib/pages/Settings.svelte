<script lang="ts">
  import Icon from "$lib/components/Icon.svelte";
  import { device, errorText, type DeviceSettings } from "$lib/device.svelte";
  import { toasts } from "$lib/toast.svelte";

  let settings = $state<DeviceSettings | null>(null);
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

  function durationText(seconds: number) {
    if (seconds === 0) return "Aus";
    if (seconds < 60) return `${seconds} Sekunden`;
    const minutes = seconds / 60;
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
        <div class="card-title">Anzeige</div>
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
          <div class="row-icon"><Icon name="play" size={16} /></div>
          <div class="row-text">
            <span class="row-name">Bildschirmschoner</span>
            <span class="hint">GIFs bzw. Ringe nach dieser Zeit ohne Bedienung</span>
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
        <div class="row">
          <div class="row-icon"><Icon name="power" size={18} /></div>
          <div class="row-text">
            <span class="row-name">Ruhezustand</span>
            <span class="hint">Display und LEDs aus nach dieser Zeit ohne Bedienung</span>
          </div>
          <select class="input select" value={settings.sleep_s} onchange={(e) => change("sleep_s", +e.currentTarget.value)}>
            {#each settings.sleep_options_s as s (s)}
              <option value={s}>{durationText(s)}</option>
            {/each}
          </select>
        </div>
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
      </section>

      <section class="card">
        <div class="card-title">Bedienung</div>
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
</style>
