<script lang="ts">
  // Tastenkombination: Aufnehmen per Tastatur oder von Hand zusammenstellen
  import { onDestroy } from "svelte";
  import {
    KEYS,
    KEY_GROUPS,
    MOD_ALT,
    MOD_CTRL,
    MOD_SHIFT,
    MOD_WIN,
    comboParts,
    keyByCode,
    modifierBit,
  } from "$lib/hid";

  // mac: Tasten mit Mac-Namen zeigen (Win-Bit = Cmd, Alt-Bit = Option)
  let { mods = $bindable(), key = $bindable(), mac = false }: { mods: number; key: number; mac?: boolean } =
    $props();

  let recording = $state(false);
  let liveMods = $state(0); // waehrend der Aufnahme gedrueckte Modifier
  let unknownKey = $state("");

  const parts = $derived(recording ? comboParts(liveMods, 0, mac) : comboParts(mods, key, mac));

  const MOD_BUTTONS = $derived(
    mac
      ? [
          { bit: MOD_CTRL, label: "Ctrl" },
          { bit: MOD_ALT, label: "Option" },
          { bit: MOD_SHIFT, label: "Umschalt" },
          { bit: MOD_WIN, label: "Cmd" },
        ]
      : [
          { bit: MOD_CTRL, label: "Strg" },
          { bit: MOD_SHIFT, label: "Umschalt" },
          { bit: MOD_ALT, label: "Alt" },
          { bit: MOD_WIN, label: "Win" },
        ],
  );

  function onKeyDown(e: KeyboardEvent) {
    e.preventDefault();
    e.stopPropagation();
    const bit = modifierBit(e.code);
    if (bit) {
      liveMods |= bit;
      return;
    }
    const def = keyByCode(e.code);
    if (!def) {
      unknownKey = e.code || e.key;
      return;
    }
    mods = liveMods;
    key = def.usage;
    stop();
  }

  function onKeyUp(e: KeyboardEvent) {
    e.preventDefault();
    liveMods &= ~modifierBit(e.code);
  }

  function start() {
    recording = true;
    liveMods = 0;
    unknownKey = "";
    window.addEventListener("keydown", onKeyDown, true);
    window.addEventListener("keyup", onKeyUp, true);
    window.addEventListener("blur", stop);
  }

  function stop() {
    recording = false;
    window.removeEventListener("keydown", onKeyDown, true);
    window.removeEventListener("keyup", onKeyUp, true);
    window.removeEventListener("blur", stop);
  }

  onDestroy(stop);

  function toggleMod(bit: number) {
    mods ^= bit;
  }
</script>

<div class="combo">
  <div class="display" class:recording>
    {#if parts.length}
      {#each parts as part, i (i)}
        {#if i > 0}<span class="plus">+</span>{/if}
        <kbd>{part}</kbd>
      {/each}
      {#if recording}<span class="plus">+</span><span class="waiting">Taste …</span>{/if}
    {:else if recording}
      <span class="waiting">Tastenkombination drücken …</span>
    {:else}
      <span class="waiting">Keine Taste</span>
    {/if}
    <span class="spacer"></span>
    {#if recording}
      <button class="btn small" onclick={stop}>Abbrechen</button>
    {:else}
      <button class="btn small" onclick={start}>
        <span class="rec-dot"></span> Aufnehmen
      </button>
    {/if}
  </div>
  {#if unknownKey && recording}
    <p class="hint">Die Taste „{unknownKey}“ wird nicht unterstützt.</p>
  {/if}

  <div class="manual">
    <div class="mods">
      {#each MOD_BUTTONS as m (m.bit)}
        <button class="mod" class:on={mods & m.bit} onclick={() => toggleMod(m.bit)}>{m.label}</button>
      {/each}
    </div>
    <select class="input key-select" bind:value={key}>
      <option value={0}>(nur Modifier)</option>
      {#each KEY_GROUPS as group (group)}
        <optgroup label={group}>
          {#each KEYS.filter((k) => k.group === group) as k (k.usage)}
            <option value={k.usage}>{k.label}</option>
          {/each}
        </optgroup>
      {/each}
    </select>
  </div>
  <p class="hint">
    {#if mac}
      Beim Aufnehmen wird die Windows- bzw. Befehlstaste zu Cmd. Kombinationen, die das System selbst abfängt
      (z. B. Ctrl + Cmd + Q), stellst du unten von Hand zusammen.
    {:else}
      Windows fängt manche Kombinationen selbst ab (z. B. Win + L). Diese stellst du unten von Hand zusammen.
    {/if}
  </p>
</div>

<style>
  .combo {
    display: flex;
    flex-direction: column;
    gap: 10px;
  }
  .display {
    display: flex;
    align-items: center;
    gap: 6px;
    min-height: 52px;
    padding: 8px 8px 8px 14px;
    border-radius: var(--radius-sm);
    border: 1px solid var(--border-strong);
    background: var(--bg);
    transition: border-color 0.15s, box-shadow 0.15s;
  }
  .display.recording {
    border-color: var(--red);
    box-shadow: 0 0 0 3px var(--red-soft);
  }
  kbd {
    font-family: var(--font);
    font-size: 13px;
    font-weight: 600;
    padding: 4px 10px;
    border-radius: 7px;
    background: var(--panel-3);
    border: 1px solid var(--border-strong);
    border-bottom-width: 3px;
  }
  .plus {
    color: var(--faint);
  }
  .waiting {
    color: var(--muted);
  }
  .spacer {
    flex: 1;
  }
  .rec-dot {
    width: 8px;
    height: 8px;
    border-radius: 50%;
    background: var(--red);
  }
  .manual {
    display: flex;
    gap: 10px;
  }
  .mods {
    display: flex;
    gap: 6px;
  }
  .mod {
    height: 38px;
    padding: 0 12px;
    border-radius: var(--radius-sm);
    border: 1px solid var(--border-strong);
    background: var(--panel-2);
    cursor: pointer;
    font-size: 13px;
    transition: background 0.15s, border-color 0.15s, color 0.15s;
  }
  .mod.on {
    background: var(--accent-soft);
    border-color: var(--accent);
    color: #b9c8ff;
  }
  .key-select {
    flex: 1;
    min-width: 0;
  }
  .hint {
    margin: 0;
  }
</style>
