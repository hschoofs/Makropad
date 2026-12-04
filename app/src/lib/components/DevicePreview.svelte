<script lang="ts">
  // Runde Vorschau der Makro-Seite, gleiche Masse wie in der Firmware (src/ui.cpp):
  // 240x240 Display, Tasten 46 px im Abstand 84 px vom Mittelpunkt, Text 110 px breit.
  import Icon from "./Icon.svelte";
  import type { Macro } from "$lib/device.svelte";

  let {
    macros,
    selected = 0,
    size = 320,
    onselect,
  }: { macros: Macro[]; selected?: number; size?: number; onselect?: (index: number) => void } = $props();

  const DISPLAY = 240;
  const RADIUS = 84;
  const BUTTON = 46;

  function position(i: number, n: number) {
    const angle = -Math.PI / 2 + (2 * Math.PI * i) / n;
    return {
      x: DISPLAY / 2 + RADIUS * Math.cos(angle) - BUTTON / 2,
      y: DISPLAY / 2 + RADIUS * Math.sin(angle) - BUTTON / 2,
    };
  }
</script>

<div class="bezel" style:width="{size}px" style:height="{size}px">
  <div class="display" style:transform="scale({(size - 28) / DISPLAY})">
    {#each macros as macro, i (i)}
      {@const p = position(i, macros.length)}
      <button
        class="key"
        class:selected={i === selected}
        style:left="{p.x}px"
        style:top="{p.y}px"
        title={macro.name}
        onclick={() => onselect?.(i)}
      >
        <Icon name={macro.symbol} size={20} />
      </button>
    {/each}
    {#if macros[selected]}
      <div class="name">{macros[selected].name}</div>
    {/if}
    <div class="hint">Klick: Ausführen</div>
  </div>
</div>

<style>
  .bezel {
    position: relative;
    border-radius: 50%;
    background: radial-gradient(circle at 30% 25%, #2a2f3a, #12151b 70%);
    box-shadow:
      0 18px 40px rgba(0, 0, 0, 0.55),
      inset 0 1px 0 rgba(255, 255, 255, 0.06);
    display: grid;
    place-items: center;
    flex: none;
  }
  .display {
    position: relative;
    width: 240px;
    height: 240px;
    border-radius: 50%;
    background: #000;
    overflow: hidden;
    transform-origin: center;
    font-family: var(--font-display);
    box-shadow: inset 0 0 0 1px rgba(255, 255, 255, 0.04);
  }
  .key {
    position: absolute;
    width: 46px;
    height: 46px;
    border-radius: 50%;
    border: 0 solid #3e63dd;
    background: #262626;
    color: #ededed;
    display: grid;
    place-items: center;
    padding: 0;
    cursor: pointer;
    transition: background 0.15s;
  }
  .key:hover {
    background: #333;
  }
  .key.selected {
    border-width: 3px;
  }
  .name {
    position: absolute;
    left: 65px;
    width: 110px;
    top: 112px;
    text-align: center;
    color: #ededed;
    font-size: 14px;
    line-height: 16px;
    transform: translateY(-50%);
    word-wrap: break-word;
  }
  .hint {
    position: absolute;
    left: 0;
    right: 0;
    top: 140px;
    text-align: center;
    color: #8a8a8a;
    font-size: 14px;
    line-height: 16px;
    transform: translateY(-50%);
  }
</style>
