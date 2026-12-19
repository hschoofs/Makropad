<script lang="ts">
  import FirmwareCard from "$lib/components/FirmwareCard.svelte";
  import Icon from "$lib/components/Icon.svelte";
  import { device } from "$lib/device.svelte";
  import { firmware } from "$lib/firmware.svelte";

  let { navigate }: { navigate: (page: string) => void } = $props();

  const info = $derived(device.status.info);
  const usedPercent = $derived(
    info && info.storage_total_kb > 0 ? Math.round((1 - info.storage_free_kb / info.storage_total_kb) * 100) : 0,
  );

  function mb(kb: number) {
    return (kb / 1024).toLocaleString("de-DE", { maximumFractionDigits: 1 });
  }

  // Freien Speicher aktuell halten, wenn die Seite geoeffnet wird
  $effect(() => {
    if (device.connected) device.refreshInfo().catch(() => {});
  });
</script>

<div class="page">
  <div class="page-header">
    <div>
      <h1>Übersicht</h1>
      <p>Alles wird auf dem Makropad gespeichert – es funktioniert auch ohne diese App.</p>
    </div>
  </div>

  <div class="hero card" class:connected={device.connected}>
    <div class="hero-visual">
      <div class="ring"></div>
      <div class="hero-icon"><Icon name={device.connected ? "ok" : "usb"} size={34} /></div>
    </div>
    <div class="hero-text">
      {#if device.connected && info}
        <h2>Makropad verbunden</h2>
        <p>Firmware {info.firmware} · {device.status.port}</p>
      {:else if device.status.state === "paused"}
        <h2>Verbindung getrennt</h2>
        <p>Der Anschluss ist frei, z. B. zum Flashen oder für den seriellen Monitor.</p>
        <button class="btn primary" onclick={() => device.setPaused(false)}>Wieder verbinden</button>
      {:else if device.status.state === "connecting"}
        <h2>Verbinde …</h2>
        <p>{device.status.port}</p>
      {:else if device.status.state === "unsupported"}
        <h2>Browser wird nicht unterstützt</h2>
        <p>Dieser Browser kann nicht mit USB-Geräten sprechen. Bitte Chrome oder Edge verwenden.</p>
      {:else if device.canChoosePort && !device.status.error}
        <h2>Makropad verbinden</h2>
        <p>Schließe das Makropad per USB an und wähle es im Fenster des Browsers aus. Das ist nur beim ersten Mal nötig.</p>
        <button class="btn primary" onclick={() => device.choosePort()}>Makropad auswählen</button>
      {:else}
        <h2>Suche Makropad …</h2>
        <p>{device.status.error ?? "Schließe das Makropad per USB an."}</p>
      {/if}
    </div>
  </div>

  {#if device.connected && info}
    <div class="tiles">
      <div class="card tile">
        <div class="card-title">Speicher</div>
        <div class="big">{mb(info.storage_free_kb)} MB <span>frei</span></div>
        <div class="bar"><div style:width="{usedPercent}%"></div></div>
        <span class="hint">{mb(info.storage_total_kb - info.storage_free_kb)} von {mb(info.storage_total_kb)} MB belegt</span>
      </div>
      <button class="card tile link" onclick={() => navigate("macros")}>
        <div class="card-title">Makros</div>
        <div class="big"><Icon name="keyboard" size={26} /></div>
        <span class="hint">Tastenkombinationen der Makro-Seite bearbeiten →</span>
      </button>
      <button class="card tile link" onclick={() => navigate("gifs")}>
        <div class="card-title">GIFs</div>
        <div class="big">{info.gifs}</div>
        <span class="hint">GIFs für den Bildschirmschoner verwalten →</span>
      </button>
    </div>
    <FirmwareCard />
  {:else if firmware.busy}
    <FirmwareCard />
  {/if}
</div>

<style>
  .hero {
    display: flex;
    align-items: center;
    gap: 28px;
    padding: 28px;
    margin-bottom: 18px;
  }
  .hero-visual {
    position: relative;
    width: 96px;
    height: 96px;
    flex: none;
    display: grid;
    place-items: center;
  }
  .ring {
    position: absolute;
    inset: 0;
    border-radius: 50%;
    border: 6px solid var(--panel-3);
    border-top-color: var(--accent);
    animation: spin 1.4s linear infinite;
  }
  .connected .ring {
    border-color: var(--green);
    animation: none;
    box-shadow: 0 0 30px var(--green-soft);
  }
  .hero-icon {
    color: var(--muted);
  }
  .connected .hero-icon {
    color: var(--green);
  }
  .hero-text h2 {
    font-family: var(--font-display);
    font-weight: 500;
    font-size: 22px;
  }
  .hero-text p {
    margin: 6px 0 14px;
    color: var(--muted);
  }
  .tiles {
    display: grid;
    grid-template-columns: repeat(3, 1fr);
    gap: 18px;
  }
  .tile {
    display: flex;
    flex-direction: column;
    gap: 10px;
    text-align: left;
  }
  .tile.link {
    cursor: pointer;
    transition: border-color 0.15s, background 0.15s;
  }
  .tile.link:hover {
    border-color: var(--accent);
  }
  .big {
    font-family: var(--font-display);
    font-size: 28px;
    font-weight: 500;
    min-height: 40px;
    display: flex;
    align-items: center;
    gap: 8px;
  }
  .big span {
    font-size: 15px;
    color: var(--muted);
  }
  .bar {
    height: 8px;
    border-radius: 4px;
    background: var(--panel-3);
    overflow: hidden;
  }
  .bar div {
    height: 100%;
    background: linear-gradient(90deg, var(--accent), #7b93ff);
    border-radius: 4px;
  }
  @keyframes spin {
    to {
      transform: rotate(360deg);
    }
  }
</style>
