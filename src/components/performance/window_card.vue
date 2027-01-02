<script setup lang="ts">
import {type WindowSample, FrameHistory, Meter} from '@app/music.metrics'

const props = defineProps<{ item: WindowSample }>()
</script>

<template>
  <VBox class="card">
    <HBox height="23" flex="0">
      <Label class="caption" role="Title" width="0" flex="1">{{ props.item.title }}</Label>
      <Label class="readout" role="Caption">{{ props.item.resolution }}</Label>
    </HBox>
    <HBox class="speed">
      <Label class="fps" :class="{
        fast: props.item.frame_ms >= 0 && props.item.frame_ms <= 8,
        warm: props.item.frame_ms > 8 && props.item.frame_ms <= 16.7,
        slow: props.item.frame_ms > 16.7
      }">{{ props.item.fps }}</Label>
      <Label class="readout" width="0" flex="1">{{ props.item.duration }}</Label>
    </HBox>
    <Label class="line" role="Caption">{{ props.item.stages }}</Label>
    <HBox class="meter">
      <Label class="unit">CPU</Label>
      <VBox width="0" flex="1" class="justify-center">
        <VBox class="track">
          <Meter :percent="props.item.cpu_rate"/>
        </VBox>
      </VBox>
      <Label class="readout value">{{ props.item.cpu }}</Label>
    </HBox>
    <HBox class="meter">
      <Label class="unit">GPU</Label>
      <VBox width="0" flex="1" class="justify-center">
        <VBox class="track">
          <Meter :percent="props.item.gpu_rate"/>
        </VBox>
      </VBox>
      <Label class="readout value">{{ props.item.gpu }}</Label>
    </HBox>
    <VBox height="40" flex="0">
      <FrameHistory :channel="props.item.id"/>
    </VBox>
    <Label class="line" role="Caption">{{ props.item.draw }}</Label>
    <Label class="line" role="Caption">{{ props.item.footer }}</Label>
  </VBox>
</template>

<style scoped>
.card {
  height: 226px;
  margin-bottom: 10px;
  flex: 0;
  border: 1px solid #ab94c02f;
  border-radius: 15px;
  padding: 12px 14px;
  gap: 2px;
  background-color: #ffffff90;
}

.caption {
  font-size: 15px;
  text-align: left;
  font-weight: bold;
}

.speed {
  height: 34px;
  flex: 0;
}

.fps {
  font-size: 21px;
  font-weight: bold;
  text-align: left;
  width: 130px;
  flex: 0;
}

.fast {
  color: #1b8868;
}

.warm {
  color: #ae6520;
}

.slow {
  color: #c12d62;
}

.readout {
  font-size: 11px;
  text-align: right;
}

.line {
  font-size: 10px;
  text-align: left;
  height: 16px;
  flex: 0;
}

.meter {
  height: 20px;
  flex: 0;
  gap: 7px;
}

.track {
  height: 5px;
  flex: 0;
}

.unit {
  width: 29px;
  flex: 0;
  font-size: 11px;
  text-align: left;
}

.value {
  width: 111px;
  flex: 0;
}

@media (prefers-color-scheme: dark) {
  .card {
    background-color: #ffffff09;
  }

  .fast {
    color: #8ee3bb;
  }

  .warm {
    color: #ffc08f;
  }

  .slow {
    color: #ff88a4;
  }
}
</style>
