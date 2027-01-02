<script setup lang="ts">
import {frame, AlbumBackdrop, Karaoke, SpectrumSeek} from '@app/music.stage'
import {detail, fetching, playing_mid} from '@app/music'
import AlbumInfo from '../components/detail/album_info.vue'
import DetailKeys from '../components/detail/detail_keys.vue'
</script>

<template>
  <Layers>
    <AlbumBackdrop/>
    <VBox>
      <VBox height="40" flex="0"/>
      <VBox :height="frame.stage" flex="0">
        <VBox v-show="frame.compact" :height="frame.side + 10" flex="0">
          <VBox height="4" flex="0"/>
          <HBox :height="frame.side" flex="0">
            <VBox :width="frame.cover_left + frame.side + 16" flex="0"/>
            <VBox class="justify-center" width="0" flex="1">
              <AlbumInfo/>
            </VBox>
            <VBox :width="frame.gutter" flex="0"/>
          </HBox>
        </VBox>
        <HBox height="0" flex="1" v-show="!fetching">
          <VBox :width="frame.lyrics_left" flex="0"/>
          <VBox :width="frame.lyrics_width" flex="0">
            <Karaoke :mid="playing_mid" :active="detail && !fetching"/>
          </VBox>
        </HBox>
      </VBox>
      <HBox :height="frame.controls" flex="0">
        <VBox :width="frame.gutter" flex="0"/>
        <VBox :width="frame.span" flex="0">
          <VBox :height="frame.controls * 0.435" flex="0">
            <SpectrumSeek/>
          </VBox>
          <VBox :height="frame.controls * 0.065" flex="0"/>
          <HBox :height="frame.controls * 0.5" flex="0">
            <VBox width="0" flex="1" class="justify-center">
              <VBox class="wide-info" v-show="!frame.compact">
                <AlbumInfo/>
              </VBox>
            </VBox>
            <DetailKeys/>
            <VBox v-show="frame.compact" width="0" flex="1"/>
          </HBox>
        </VBox>
      </HBox>
    </VBox>
  </Layers>
</template>

<style scoped>
.wide-info {
  padding-right: 24px;
  justify-content: center;
}
</style>
