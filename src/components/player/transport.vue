<script setup lang="ts">
import {ref} from 'yuri-ui'
import {PlayButton, SkipButton, OrderButton, VolumeButton, VolumeSlider} from '@app/music.widgets'
import {
  previous_track, next_track, toggle_playback, toggle_order, playing, buffering, random_order, muted, volume_percent
} from '@app/music'

const volumeOpen = ref(false)

function toggleVolume(): void {
  volumeOpen.value = !volumeOpen.value
}
</script>

<template>
  <HBox class="transport">
    <VBox class="key" :title="random_order ? '随机播放' : '顺序播放'">
      <OrderButton :random="random_order" @click="toggle_order()"/>
    </VBox>
    <VBox class="key" title="上一首">
      <SkipButton :previous="true" :large="false" @click="previous_track()"/>
    </VBox>
    <VBox class="main-key" :title="playing ? '暂停' : '播放'">
      <PlayButton :playing="playing" :loading="buffering" :large="false" @click="toggle_playback()"/>
    </VBox>
    <VBox class="key" title="下一首">
      <SkipButton :previous="false" :large="false" @click="next_track()"/>
    </VBox>
    <VBox class="key">
      <VolumeButton :muted="muted" :open="volumeOpen" @click="toggleVolume()"/>
      <Popup v-model="volumeOpen" placement="top" gap="8">
        <VBox class="volume">
          <VBox height="100" flex="0">
            <VolumeSlider/>
          </VBox>
          <Label class="percent">{{ volume_percent }}</Label>
        </VBox>
      </Popup>
    </VBox>
  </HBox>
</template>

<style scoped>
.transport {
  height: 44px;
  flex: 0;
  gap: 4px;
  justify-content: center;
}

.key {
  width: 48px;
  min-width: 32px;
  flex: 0;
  justify-content: center;
}

.main-key {
  width: 40px;
  flex: 0;
  justify-content: center;
}

.volume {
  width: 48px;
  height: 142px;
  flex: 0;
  gap: 4px;
  padding: 10px 7px;
  border: 1px solid #8097b250;
  border-radius: 16px;
  background-color: #fffafc;
}

.percent {
  height: 18px;
  flex: 0;
  font-size: 12px;
  text-align: center;
}

@media (prefers-color-scheme: dark) {
  .volume {
    background-color: #282339;
  }
}
</style>
