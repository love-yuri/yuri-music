<script setup lang="ts">
import {SeekBar, NowCover, FavoriteButton} from '@app/music.widgets'
import {song, artist, open_detail, desktop_lyrics, narrow, playing_mid, toggle_favorite} from '@app/music'
import {elapsed, duration, lyrics_supported, lyrics} from '@app/music'
import Transport from './transport.vue'
import Quality from './quality.vue'
import '../../assets/styles/shared.css'
</script>

<template>
  <VBox height="90" flex="0" class="arrive">
    <VBox class="rule"/>
    <HBox class="bar" :class="{ small: narrow }">
      <HBox class="touch track" :class="{ dense: narrow }" width="0" flex="1" :min-width="narrow ? 104 : 162"
            @click="open_detail()">
        <VBox width="54" flex="0">
          <NowCover/>
        </VBox>
        <VBox width="0" flex="1" v-show="!narrow" class="justify-center">
          <Label class="row-title" role="Title">{{ song }}</Label>
          <Label class="metadata" role="Caption">{{ artist }}</Label>
        </VBox>
        <VBox v-if="playing_mid != ''" class="action-slot">
          <FavoriteButton :mid="playing_mid" @click="toggle_favorite(playing_mid)"/>
        </VBox>
      </HBox>
      <VBox width="0" flex="2" min-width="204" max-width="600">
        <Transport/>
        <HBox class="progress">
          <Label class="clock text-right">{{ elapsed }}</Label>
          <VBox width="0" flex="1">
            <SeekBar/>
          </VBox>
          <Label class="clock left">{{ duration }}</Label>
        </HBox>
      </VBox>
      <VBox width="0" flex="1" :min-width="narrow ? 46 : 96" class="justify-center">
        <HBox class="tools">
          <VBox v-if="!narrow" width="46" flex="0" class="justify-center">
            <Quality/>
          </VBox>
          <VBox v-if="lyrics_supported" class="touch lyrics" title="桌面歌词" @click="desktop_lyrics()">
            <Label class="character" :class="{ 'active-ink': lyrics }">词</Label>
          </VBox>
        </HBox>
        <HBox v-if="narrow" class="bottom-badge">
          <Quality/>
        </HBox>
      </VBox>
    </HBox>
  </VBox>
</template>

<style scoped>
.bar {
  flex: 1;
  padding: 9px 25px;
  gap: 16px;
}

.small {
  padding: 9px 5px;
  gap: 4px;
}

.track {
  padding: 8px;
  gap: 11px;
}

.dense {
  padding: 8px 4px;
  gap: 6px;
}

.progress {
  height: 26px;
  flex: 0;
  gap: 4px;
}

.clock {
  width: 42px;
  flex: 0;
  font-size: 12px;
}

.tools {
  height: 40px;
  flex: 0;
  gap: 10px;
  justify-content: flex-end;
  align-items: center;
}

.bottom-badge {
  height: 23px;
  flex: 0;
  justify-content: flex-end;
}

.lyrics {
  width: 40px;
  flex: 0;
  height: 40px;
}

.character {
  text-align: center;
  font-weight: bold;
  font-size: 20px;
  flex: 1;
}
</style>
