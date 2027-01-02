<script setup lang="ts">
import {summary, windows} from '@app/music.metrics'
import Stat from '../components/performance/stat.vue'
import WindowCard from '../components/performance/window_card.vue'
import '../assets/styles/shared.css'
</script>

<template>
  <VBox class="dashboard">
    <HBox class="heading">
      <Label role="Title" class="section">渲染性能</Label>
      <VBox width="0" flex="1"/>
      <Label class="status">● 实时采样 · 5 Hz</Label>
    </HBox>
    <HBox class="summary">
      <Stat caption="应用 FPS" :value="summary.loop"/>
      <Stat caption="窗口 FPS" :value="summary.total"/>
      <Stat caption="CPU 占用" :value="summary.cpu"/>
      <Stat caption="GPU 占用" :value="summary.gpu"/>
    </HBox>
    <Label class="section-title" role="Title">{{ summary.heading }}</Label>
    <ScrollArea height="0" flex="1">
      <VBox class="cards">
        <WindowCard v-for="row in windows" :key="row.id" :item="row"/>
      </VBox>
    </ScrollArea>
    <Label class="foot" role="Caption">空闲帧指无布局、动画和输入的纯重绘帧</Label>
  </VBox>
</template>

<style scoped>
.dashboard {
  padding: 14px 16px;
  gap: 10px;
}

.heading {
  height: 34px;
  flex: 0;
}

.status {
  color: #278463;
  font-size: 12px;
  text-align: right;
  width: 158px;
  flex: 0;
}

.summary {
  height: 76px;
  flex: 0;
  padding: 9px 8px;
  border-radius: 15px;
  background-color: #a291bb18;
}

.section-title {
  height: 25px;
  flex: 0;
  text-align: left;
  font-size: 15px;
}

.cards {
  padding-right: 5px;
}

.foot {
  font-size: 11px;
  text-align: left;
  height: 18px;
  flex: 0;
}

@media (prefers-color-scheme: dark) {
  .status {
    color: #8ee3bb;
  }
}
</style>
