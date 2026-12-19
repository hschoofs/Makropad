<script lang="ts">
  // Karte "Firmware" (Uebersicht): Version anzeigen, firmware.bin auswaehlen, Update uebertragen
  import Icon from "$lib/components/Icon.svelte";
  import { device, errorText } from "$lib/device.svelte";
  import { compareVersions, firmware, readFirmwareFile, updateSupported } from "$lib/firmware.svelte";
  import { toasts } from "$lib/toast.svelte";

  const info = $derived(device.status.info);
  const supported = $derived(updateSupported(info));
  const comparison = $derived(firmware.file && info ? compareVersions(firmware.file.version, info.firmware) : 0);

  let fileInput: HTMLInputElement;

  async function onPicked() {
    const picked = fileInput.files?.[0];
    fileInput.value = "";
    if (!picked) return;
    try {
      const data = new Uint8Array(await picked.arrayBuffer());
      firmware.select(readFirmwareFile(picked.name, data));
    } catch (e) {
      firmware.select(null);
      toasts.error(errorText(e));
    }
  }

  function kb(bytes: number) {
    return Math.round(bytes / 1024).toLocaleString("de-DE");
  }

  const phaseText: Record<string, string> = {
    sending: "Übertrage …",
    checking: "Makropad prüft die Firmware …",
    restarting: "Makropad startet neu …",
  };
</script>

<input bind:this={fileInput} type="file" accept=".bin" hidden onchange={onPicked} />

<section class="card firmware">
  <div class="card-title">Firmware</div>

  {#if firmware.busy}
    <!-- auch waehrend des Neustarts sichtbar, wenn das Geraet kurz getrennt ist -->
    <p class="status">{phaseText[firmware.phase]}</p>
    <div class="bar" class:indeterminate={firmware.phase !== "sending"}>
      <div style:width="{firmware.phase === 'sending' ? firmware.progress : 100}%"></div>
    </div>
    <p class="hint">Nicht ausstecken. Bricht die Übertragung ab, läuft die bisherige Version einfach weiter.</p>
  {:else if info}
    <div class="row">
      <div class="version">
        <span class="big">{info.firmware}</span>
        {#if info.firmware_pending}
          <span class="badge">auf Probe</span>
        {/if}
      </div>
      <button class="btn" disabled={!supported} onclick={() => fileInput.click()}>
        <Icon name="directory" size={16} /> Datei wählen …
      </button>
    </div>

    {#if !supported}
      <p class="hint">
        Diese Firmware kann sich noch nicht über die App aktualisieren. Einmal per Kabel flashen (Boot-Taste beim
        Einstecken halten), danach geht es hier.
      </p>
    {:else if firmware.file}
      <div class="file">
        <div>
          <strong>Version {firmware.file.version}</strong>
          <span class="hint">{firmware.file.name} · {kb(firmware.file.data.length)} KB</span>
          {#if comparison === 0}
            <span class="hint warn">Diese Version ist schon installiert.</span>
          {:else if comparison < 0}
            <span class="hint warn">Älter als die installierte Version {info.firmware}.</span>
          {/if}
        </div>
        <div class="actions">
          <button class="btn" onclick={() => firmware.select(null)}>Abbrechen</button>
          <button class="btn primary" onclick={() => firmware.install()}>
            <Icon name="download" size={16} /> Installieren
          </button>
        </div>
      </div>
    {:else if firmware.phase === "done"}
      <p class="status ok"><Icon name="ok" size={16} /> Version {firmware.installed} installiert.</p>
      <p class="hint">Sie läuft die ersten Sekunden auf Probe; stürzt sie ab, kehrt das Makropad zur vorigen zurück.</p>
    {:else if firmware.phase === "error"}
      <p class="status error"><Icon name="warning" size={16} /> {errorText(firmware.error)}</p>
    {:else}
      <p class="hint">
        {#if info.firmware_rolled_back}
          Das letzte Update ist beim Start abgestürzt; die vorige Version läuft wieder.
        {:else}
          Neue Version als <code>firmware.bin</code> auswählen. Einstellungen, Makros und das Laufwerk bleiben erhalten.
        {/if}
      </p>
    {/if}
  {/if}
</section>

<style>
  .firmware {
    margin-top: 18px;
  }
  .row {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 16px;
  }
  .version {
    display: flex;
    align-items: center;
    gap: 10px;
  }
  .big {
    font-family: var(--font-display);
    font-size: 28px;
    font-weight: 500;
  }
  .badge {
    font-size: 12px;
    padding: 2px 8px;
    border-radius: 999px;
    background: var(--panel-3);
    color: var(--muted);
  }
  .hint {
    display: block;
    margin-top: 10px;
  }
  .warn {
    color: #ffb35c;
  }
  .file {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 16px;
    margin-top: 14px;
    padding: 14px;
    border-radius: var(--radius-sm);
    background: var(--panel-2);
  }
  .file .hint {
    margin-top: 4px;
  }
  .actions {
    display: flex;
    gap: 8px;
  }
  .status {
    display: flex;
    align-items: center;
    gap: 8px;
    margin: 14px 0 10px;
  }
  .status.ok {
    color: var(--green);
  }
  .status.error {
    color: var(--red);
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
    transition: width 0.2s;
  }
  .bar.indeterminate div {
    animation: pulse 1.2s ease-in-out infinite;
  }
  @keyframes pulse {
    50% {
      opacity: 0.4;
    }
  }
</style>
