<script setup lang="ts">
import {
  tracks,
  notice,
  busy,
  route,
  title,
  subtitle,
  retry,
  play_all,
  next_page,
  navigate,
  login_needed
} from '@app/music'
import {RefreshButton, Glyph} from '@app/music.widgets'
import SongRow from '../components/song_row.vue'
import Empty from '../components/empty.vue'
import '../assets/styles/shared.css'
</script>

<template>
  <VBox class="arrive">
    <HBox height="72" flex="0" class="gap-3 list-heading">
      <VBox v-if="route == 'album'" class="touch tap" title="返回收藏的专辑" @click="navigate('albums')">
        <Glyph name="back" :active="false"/>
      </VBox>
      <VBox width="0" flex="1">
        <Label role="Title" class="header">{{ title }}</Label>
        <VBox v-if="tracks.length > 0 && notice != ''" class="touch page-retry" title="重试加载下一页" @click="retry()">
          <Label class="subtitle active-ink" role="Caption">{{ notice }}</Label>
        </VBox>
        <Label v-else role="Caption" class="subtitle">{{ subtitle }}</Label>
      </VBox>
      <VBox v-if="tracks.length > 0" width="116" class="justify-center">
        <Button width="110" class="primary" variant="Primary" @click="play_all()">播放全部</Button>
      </VBox>
      <VBox v-if="!login_needed" class="action-slot">
        <RefreshButton :busy="busy && tracks.length == 0" @click="retry()"/>
      </VBox>
    </HBox>
    <Layers height="0" flex="1">
      <Empty v-if="tracks.length == 0"/>
      <LazyColumn v-else item-height="64" overscan="3" prefetch="12" @reach-end="next_page()">
        <SongRow v-for="item in tracks" :key="item.mid" :track="item"/>
      </LazyColumn>
    </Layers>
  </VBox>
</template>
