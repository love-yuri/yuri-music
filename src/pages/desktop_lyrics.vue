<script setup lang="ts">
import {
  LyricsSurface, LyricInk, DesktopPrevious, DesktopNext, revealed, increase_font, decrease_font, close_lyrics
} from '@app/music.desktop'
import {previous_track, next_track, toggle_playback} from '@app/music'
</script>

<template>
  <LyricsSurface @toggle="toggle_playback()">
    <HBox class="panel">
      <VBox v-show="revealed" class="arrow">
        <DesktopPrevious @click="previous_track()"/>
      </VBox>
      <LyricInk/>
      <VBox v-show="revealed" class="arrow">
        <DesktopNext @click="next_track()"/>
      </VBox>
      <template #contextmenu>
        <MenuItem @click="increase_font()">字号增大</MenuItem>
        <MenuItem @click="decrease_font()">字号减小</MenuItem>
        <MenuSeparator/>
        <MenuItem @click="close_lyrics()">关闭桌面歌词</MenuItem>
      </template>
    </HBox>
  </LyricsSurface>
</template>

<style scoped>
.panel {
  padding: 0 8px;
  gap: 8px;
}

.arrow {
  width: 42px;
  flex: 0;
  justify-content: center;
}
</style>
