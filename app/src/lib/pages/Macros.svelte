<script lang="ts">
  import DevicePreview from "$lib/components/DevicePreview.svelte";
  import Icon from "$lib/components/Icon.svelte";
  import KeyCombo from "$lib/components/KeyCombo.svelte";
  import { device, errorText, type Macro } from "$lib/device.svelte";
  import { MOD_CTRL, comboParts } from "$lib/hid";
  import { SYMBOLS } from "$lib/symbols";
  import { toasts } from "$lib/toast.svelte";

  const NAME_MAX_BYTES = 32;

  let macros = $state<Macro[]>([]);
  let savedJson = $state(""); // Stand auf dem Geraet
  // Index jedes Makros auf dem Geraet (-1 = neu): beim Speichern zieht die Knopf-Belegung mit
  let origins: number[] = [];
  let symbols = $state<string[]>([]);
  let selected = $state(0);
  let loading = $state(false);
  let saving = $state(false);
  let loaded = $state(false);

  const maxMacros = $derived(device.status.info?.macros_max ?? 8);
  const dirty = $derived(loaded && JSON.stringify(macros) !== savedJson);
  const current = $derived(macros[selected]);
  const nameBytes = $derived(current ? new TextEncoder().encode(current.name).length : 0);
  const nameError = $derived(
    !current ? "" : current.name.trim() === "" ? "Bitte einen Namen eingeben." : nameBytes > NAME_MAX_BYTES ? "Der Name ist zu lang." : "",
  );
  const comboError = $derived(current && current.key === 0 && current.mods === 0 ? "Bitte eine Taste wählen." : "");
  const invalid = $derived(
    macros.some(
      (m) => m.name.trim() === "" || new TextEncoder().encode(m.name).length > NAME_MAX_BYTES || (m.key === 0 && m.mods === 0),
    ),
  );
  // Nur Symbole anbieten, die das Geraet kennt und fuer die es ein Bild gibt
  const pickable = $derived(symbols.filter((s) => SYMBOLS[s]));

  // Beim Verbinden (und nach einer Unterbrechung) neu laden
  $effect(() => {
    if (device.connected && !loaded && !loading) load();
    if (!device.connected) loaded = false;
  });

  async function load() {
    loading = true;
    try {
      const res = await device.request<{ macros: Macro[]; symbols: string[] }>("get_macros");
      macros = res.macros;
      origins = res.macros.map((_, i) => i);
      symbols = res.symbols;
      savedJson = JSON.stringify(res.macros);
      selected = Math.min(selected, macros.length - 1);
      loaded = true;
    } catch (e) {
      toasts.error(errorText(e));
    } finally {
      loading = false;
    }
  }

  async function save() {
    saving = true;
    try {
      const payload = macros.map((m) => ({ ...m, name: m.name.trim() }));
      const remap: number[] = new Array(JSON.parse(savedJson).length).fill(-1);
      origins.forEach((origin, i) => {
        if (origin >= 0) remap[origin] = i;
      });
      await device.request("set_macros", { macros: payload, remap });
      macros = payload;
      origins = payload.map((_, i) => i);
      savedJson = JSON.stringify(payload);
      toasts.success("Makros auf dem Makropad gespeichert");
      return true;
    } catch (e) {
      toasts.error(errorText(e));
      return false;
    } finally {
      saving = false;
    }
  }

  function discard() {
    macros = JSON.parse(savedJson);
    origins = macros.map((_, i) => i);
    selected = Math.min(selected, macros.length - 1);
  }

  async function test() {
    if (dirty && !(await save())) return;
    try {
      await device.request("run_macro", { index: selected });
    } catch (e) {
      toasts.error(errorText(e));
    }
  }

  function add() {
    macros.push({ name: "Kopieren", symbol: "copy", mods: MOD_CTRL, key: 0x06 });
    origins.push(-1);
    selected = macros.length - 1;
  }

  function remove() {
    if (macros.length <= 1) return;
    macros.splice(selected, 1);
    origins.splice(selected, 1);
    selected = Math.min(selected, macros.length - 1);
  }

  function move(direction: -1 | 1) {
    const target = selected + direction;
    if (target < 0 || target >= macros.length) return;
    [macros[selected], macros[target]] = [macros[target], macros[selected]];
    [origins[selected], origins[target]] = [origins[target], origins[selected]];
    selected = target;
  }
</script>

<div class="page">
  <div class="page-header">
    <div>
      <h1>Makros</h1>
      <p>Auf dem Makropad nach oben wischen öffnet diese Seite. Drehen wählt, Klick führt aus.</p>
    </div>
    <div class="actions">
      {#if dirty}<span class="unsaved">Ungespeicherte Änderungen</span>{/if}
      <button class="btn" onclick={discard} disabled={!dirty || saving}>Verwerfen</button>
      <button class="btn primary" onclick={save} disabled={!dirty || saving || invalid || !device.connected}>
        {saving ? "Speichere …" : "Auf Makropad speichern"}
      </button>
    </div>
  </div>

  {#if !device.connected}
    <div class="card empty">Verbinde das Makropad per USB, um die Makros zu bearbeiten.</div>
  {:else if !loaded}
    <div class="card empty">Lade Makros …</div>
  {:else}
    <div class="layout">
      <div class="left">
        <DevicePreview {macros} {selected} size={340} onselect={(i) => (selected = i)} />
        <div class="list">
          {#each macros as m, i (i)}
            <button class="list-item" class:active={i === selected} onclick={() => (selected = i)}>
              <span class="list-icon"><Icon name={m.symbol} size={18} /></span>
              <span class="list-name">{m.name || "Ohne Namen"}</span>
              <span class="list-combo">{comboParts(m.mods, m.key).join(" + ")}</span>
            </button>
          {/each}
          <button class="list-add" onclick={add} disabled={macros.length >= maxMacros}>
            + Makro hinzufügen {#if macros.length >= maxMacros}(max. {maxMacros}){/if}
          </button>
        </div>
      </div>

      {#if current}
        <div class="card editor">
          <div class="editor-head">
            <div class="editor-icon"><Icon name={current.symbol} size={30} /></div>
            <div class="editor-title">
              <span class="hint">Makro {selected + 1} von {macros.length}</span>
              <h2>{current.name || "Ohne Namen"}</h2>
            </div>
            <div class="order">
              <button class="btn small ghost" title="Nach vorne" onclick={() => move(-1)} disabled={selected === 0}>
                <Icon name="left" size={14} />
              </button>
              <button
                class="btn small ghost"
                title="Nach hinten"
                onclick={() => move(1)}
                disabled={selected === macros.length - 1}
              >
                <Icon name="right" size={14} />
              </button>
            </div>
          </div>

          <div class="field">
            <label class="field-label" for="macro-name">Name</label>
            <input id="macro-name" class="input" bind:value={current.name} maxlength="40" />
            <div class="field-foot">
              <span class="error">{nameError}</span>
              <span class="hint">{nameBytes}/{NAME_MAX_BYTES}</span>
            </div>
          </div>

          <div class="field">
            <span class="field-label">Tastenkombination</span>
            <KeyCombo bind:mods={current.mods} bind:key={current.key} />
            {#if comboError}<span class="error">{comboError}</span>{/if}
          </div>

          <div class="field">
            <span class="field-label">Symbol</span>
            <div class="symbols">
              {#each pickable as s (s)}
                <button
                  class="symbol"
                  class:active={current.symbol === s}
                  title={s}
                  onclick={() => (current.symbol = s)}
                >
                  <Icon name={s} size={20} />
                </button>
              {/each}
            </div>
          </div>

          <div class="editor-actions">
            <button class="btn danger" onclick={remove} disabled={macros.length <= 1}>Löschen</button>
            <span class="spacer"></span>
            <button class="btn" onclick={test} disabled={saving || invalid}>
              <Icon name="play" size={12} />
              {dirty ? "Speichern & testen" : "Testen"}
            </button>
          </div>
        </div>
      {/if}
    </div>
  {/if}
</div>

<style>
  .actions {
    display: flex;
    align-items: center;
    gap: 10px;
  }
  .unsaved {
    font-size: 13px;
    color: var(--orange);
    margin-right: 6px;
  }
  .empty {
    color: var(--muted);
    text-align: center;
    padding: 48px;
  }
  .layout {
    display: grid;
    grid-template-columns: 360px 1fr;
    gap: 28px;
    align-items: start;
  }
  .left {
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 22px;
  }
  .list {
    width: 100%;
    display: flex;
    flex-direction: column;
    gap: 4px;
  }
  .list-item {
    display: flex;
    align-items: center;
    gap: 12px;
    padding: 9px 12px;
    border-radius: var(--radius-sm);
    border: 1px solid transparent;
    background: transparent;
    cursor: pointer;
    text-align: left;
    transition: background 0.15s;
  }
  .list-item:hover {
    background: var(--panel);
  }
  .list-item.active {
    background: var(--panel);
    border-color: var(--border-strong);
  }
  .list-icon {
    width: 30px;
    height: 30px;
    border-radius: 50%;
    background: var(--panel-3);
    display: grid;
    place-items: center;
    flex: none;
  }
  .list-name {
    flex: 1;
    min-width: 0;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }
  .list-combo {
    font-size: 12px;
    color: var(--muted);
    white-space: nowrap;
  }
  .list-add {
    margin-top: 6px;
    height: 38px;
    border-radius: var(--radius-sm);
    border: 1px dashed var(--border-strong);
    background: transparent;
    color: var(--muted);
    cursor: pointer;
    transition: color 0.15s, border-color 0.15s;
  }
  .list-add:hover:not(:disabled) {
    color: var(--text);
    border-color: var(--accent);
  }
  .list-add:disabled {
    opacity: 0.5;
    cursor: default;
  }
  .editor {
    display: flex;
    flex-direction: column;
    gap: 22px;
    padding: 24px;
  }
  .editor-head {
    display: flex;
    align-items: center;
    gap: 14px;
  }
  .editor-icon {
    width: 54px;
    height: 54px;
    border-radius: 50%;
    background: #262626;
    border: 3px solid var(--accent);
    display: grid;
    place-items: center;
    flex: none;
  }
  .editor-title {
    flex: 1;
    min-width: 0;
  }
  .editor-title h2 {
    font-family: var(--font-display);
    font-weight: 500;
    font-size: 20px;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }
  .order {
    display: flex;
    gap: 4px;
  }
  .field {
    display: flex;
    flex-direction: column;
  }
  .field-foot {
    display: flex;
    justify-content: space-between;
    margin-top: 4px;
    min-height: 18px;
  }
  .error {
    font-size: 12.5px;
    color: #ff8a8d;
  }
  .symbols {
    display: grid;
    grid-template-columns: repeat(auto-fill, minmax(40px, 1fr));
    gap: 6px;
  }
  .symbol {
    aspect-ratio: 1;
    border-radius: var(--radius-sm);
    border: 1px solid var(--border);
    background: var(--panel-2);
    display: grid;
    place-items: center;
    cursor: pointer;
    color: var(--muted);
    transition: background 0.12s, color 0.12s, border-color 0.12s;
  }
  .symbol:hover {
    color: var(--text);
    background: var(--panel-3);
  }
  .symbol.active {
    color: white;
    border-color: var(--accent);
    background: var(--accent-soft);
  }
  .editor-actions {
    display: flex;
    align-items: center;
    gap: 10px;
    padding-top: 6px;
    border-top: 1px solid var(--border);
    padding-top: 18px;
  }
  .spacer {
    flex: 1;
  }
</style>
