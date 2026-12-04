<script lang="ts">
  // LVGL-Symbol wie auf dem Display, eingefaerbt mit der aktuellen Textfarbe
  import { SYMBOLS } from "$lib/symbols";

  let { name, size = 20 }: { name: string; size?: number } = $props();

  // Die Symbole stammen aus der 48-px-Schrift; 'size' ist die Hoehe einer typischen Zeile
  const symbol = $derived(SYMBOLS[name]);
  const scale = $derived(size / 48);
</script>

{#if symbol}
  <span
    class="icon"
    style="width: {symbol.width * scale}px; height: {symbol.height * scale}px; mask-image: url({symbol.src}); -webkit-mask-image: url({symbol.src});"
  ></span>
{:else}
  <span class="icon-missing" style:font-size="{size * 0.5}px">{name}</span>
{/if}

<style>
  .icon {
    display: inline-block;
    flex: none;
    background-color: currentColor;
    mask-size: 100% 100%;
    -webkit-mask-size: 100% 100%;
    mask-repeat: no-repeat;
    -webkit-mask-repeat: no-repeat;
  }
  .icon-missing {
    opacity: 0.6;
  }
</style>
