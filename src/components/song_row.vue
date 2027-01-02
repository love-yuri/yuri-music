<script setup lang="ts">
import type {Track} from '@app/music.library'
import {Thumbnail, FavoriteButton} from '@app/music.widgets'
import {play_track, enqueue, toggle_favorite, playing_mid, narrow} from '@app/music'
import '../assets/styles/shared.css'

const props = defineProps<{ track: Track }>()
</script>

<template>
  <HBox class="touch track" @click="play_track(props.track.mid)">
    <VBox class="jacket">
      <Thumbnail :mid="props.track.cover"/>
    </VBox>
    <VBox width="0" flex="3" class="justify-center">
      <Label role="Title" class="row-title"
             :class="{ 'active-ink': playing_mid == props.track.mid }">
        {{ props.track.title }}
      </Label>
      <Label role="Caption" class="metadata">{{ props.track.artist }}</Label>
    </VBox>
    <Label width="0" flex="2" role="Caption" class="left" v-show="!narrow">{{ props.track.album }}</Label>
    <Label width="52" flex="0" role="Caption" class="text-right">{{ props.track.time }}</Label>
    <VBox class="action-slot">
      <FavoriteButton :mid="props.track.mid" @click="toggle_favorite(props.track.mid)"/>
    </VBox>
    <template #contextmenu>
      <MenuItem @click="enqueue(props.track.mid)">下一首播放</MenuItem>
    </template>
  </HBox>
</template>

<style scoped>
.track {
  height: 64px;
  flex: 0;
  padding: 9px 10px;
  gap: 14px;
}

.jacket {
  width: 46px;
  flex: 0;
}
</style>
