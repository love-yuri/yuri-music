<script setup lang="ts">
import {frame, DetailOrder, DetailPrevious, DetailToggle, DetailNext, DetailLyrics} from '@app/music.stage'
import {
  previous_track, next_track, toggle_order, toggle_playback, desktop_lyrics,
  lyrics_supported, random_order, playing
} from '@app/music'
</script>

<template>
  <HBox :width="frame.keys" flex="0">
    <VBox class="key" :title="random_order ? '随机播放' : '顺序播放'">
      <VBox class="target">
        <DetailOrder @click="toggle_order()"/>
      </VBox>
    </VBox>
    <VBox :width="frame.pitch - 40" flex="0"/>
    <VBox class="key" title="上一首">
      <VBox class="target">
        <DetailPrevious @click="previous_track()"/>
      </VBox>
    </VBox>
    <VBox :width="frame.pitch - 20 - frame.key * 0.5" flex="0"/>
    <VBox class="justify-center" :width="frame.key" flex="0" :title="playing ? '暂停' : '播放'">
      <VBox :height="frame.key" flex="0">
        <DetailToggle @click="toggle_playback()"/>
      </VBox>
    </VBox>
    <VBox :width="frame.pitch - 20 - frame.key * 0.5" flex="0"/>
    <VBox class="key" title="下一首">
      <VBox class="target">
        <DetailNext @click="next_track()"/>
      </VBox>
    </VBox>
    <VBox :width="frame.pitch - 40" flex="0"/>
    <VBox class="key">
      <VBox class="target" title="桌面歌词" v-show="lyrics_supported">
        <DetailLyrics @click="desktop_lyrics()"/>
      </VBox>
    </VBox>
  </HBox>
</template>

<style scoped>
.key {
  width: 40px;
  flex: 0;
  justify-content: center;
}

.target {
  height: 43px;
  flex: 0;
}
</style>
