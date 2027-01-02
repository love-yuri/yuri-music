<script setup lang="ts">
import {RefreshButton, Glyph, Thumbnail} from '@app/music.widgets'
import {albums, busy, notice, login_needed, next_page, retry, open_album, narrow} from '@app/music'
import Empty from '../components/empty.vue'
import '../assets/styles/shared.css'
</script>

<template>
  <VBox class="arrive">
    <HBox height="50" flex="0">
      <Label class="header" role="Title" width="240">我收藏的专辑</Label>
      <VBox flex="1"/>
      <VBox v-if="!login_needed" class="action-slot">
        <RefreshButton :busy="busy && albums.length == 0" @click="retry()"/>
      </VBox>
    </HBox>
    <VBox v-if="albums.length > 0 && notice != ''" class="touch page-retry list-heading" title="重试加载下一页"
          @click="retry()">
      <Label class="subtitle active-ink" role="Caption">{{ notice }}</Label>
    </VBox>
    <Label v-else class="subtitle list-heading" role="Caption">按收藏顺序排列</Label>
    <Layers height="0" flex="1">
      <Empty v-if="albums.length == 0"/>
      <LazyColumn v-else item-height="96" prefetch="8" @reach-end="next_page()">
        <HBox v-for="record in albums" :key="record.mid" class="touch record" @click="open_album(record.mid)">
          <VBox width="76" flex="0">
            <Thumbnail :mid="record.cover"/>
          </VBox>
          <VBox class="justify-center" width="0" flex="1">
            <Label class="record-title" role="Title">{{ record.title }}</Label>
            <Label class="metadata" role="Caption">{{ record.artist }}</Label>
          </VBox>
          <Label width="80" flex="0" role="Caption" class="text-right" v-show="!narrow">{{ record.count }}</Label>
          <VBox class="icon">
            <Glyph name="forward" :active="false"/>
          </VBox>
        </HBox>
      </LazyColumn>
    </Layers>
  </VBox>
</template>

<style scoped>
.record {
  height: 96px;
  padding: 10px;
  gap: 18px;
}

.record-title {
  height: 32px;
  flex: 0;
  font-size: 18px;
  font-weight: bold;
  text-align: left;
}
</style>
