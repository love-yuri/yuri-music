<script setup lang="ts">
import {Glyph} from '@app/music.widgets'
import {compact, navigate} from '@app/music'
import '../../assets/styles/shared.css'

const props = defineProps<{ id: string; icon: string; label: string; chosen: boolean }>()
</script>

<template>
  <Layers class="slot" :title="compact ? props.label : ''" @click="navigate(props.id)">
    <VBox class="selected" v-show="props.chosen"/>
    <HBox class="touch entry" :class="{ small: compact }">
      <VBox class="icon">
        <Glyph :name="props.icon" :active="props.chosen"/>
      </VBox>
      <Label v-show="!compact" role="Title" class="name"
             :class="{ 'active-ink': props.chosen }">
        {{ props.label }}
      </Label>
    </HBox>
  </Layers>
</template>

<style scoped>
.slot {
  height: 44px;
  flex: 0;
}

.entry {
  padding: 0px 13px;
  gap: 12px;
}

.small {
  padding: 0px 4px 0px 7px;
}

.name {
  font-size: 15px;
  text-align: left;
}

.selected {
  background-color: #ffb09c1e;
  border-radius: 12px;
}

@media (prefers-color-scheme: light) {
  .selected {
    background-color: #ffffffa8;
  }
}
</style>
