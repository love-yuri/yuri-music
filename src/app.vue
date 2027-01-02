<app lang="json">
{
  "window": { "module": "main_window", "type": "MainWindow" },
  "services": [
    { "module": "music.artwork", "type": "music::ArtworkCache" },
    { "module": "music.stage", "type": "music::StageModel" },
    { "module": "music.metrics", "type": "music::MonitorModel" },
    { "module": "music.library", "type": "music::Library" }
  ]
}
</app>

<script setup lang="ts">
import {Backdrop} from '@app/music.scenery'
import {panel, compact, has_song, route} from '@app/music'
import Sidebar from './components/layout/sidebar.vue'
import PlayerBar from './components/player/player_bar.vue'
import Home from './pages/home.vue'
import Tracks from './pages/tracks.vue'
import Albums from './pages/albums.vue'
import Radio from './pages/radio.vue'
import Account from './pages/account.vue'
</script>

<template>
  <Layers>
    <Backdrop/>
    <VBox class="shell">
      <HBox height="0" flex="1">
        <VBox :width="compact ? 77 : 194" flex="0">
          <Sidebar/>
        </VBox>
        <VBox width="0" flex="1" class="content"
              :class="{ condensed: compact, 'to-player': panel == 'list' || panel == 'albums' || panel == 'home' }">
          <Layers flex="1">
            <Home v-if="panel == 'home'"/>
            <Tracks v-if="panel == 'list'" :key="route"/>
            <Albums v-if="panel == 'albums'"/>
            <Radio v-if="panel == 'radio'"/>
            <Account v-if="panel == 'account'"/>
          </Layers>
        </VBox>
      </HBox>
      <PlayerBar v-if="has_song"/>
    </VBox>
  </Layers>
</template>

<style scoped>
.shell {
  padding-top: 40px;
}

.content {
  padding: 10px 35px 0px 20px;
  margin-bottom: 14px;
}

.condensed {
  padding: 6px 16px 0px 5px;
  margin-bottom: 10px;
}

.to-player {
  margin-bottom: 0px;
}
</style>
