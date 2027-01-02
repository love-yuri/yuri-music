<script setup lang="ts">
import {compact, route, toggle_theme, dark} from '@app/music'
import {Glyph} from '@app/music.widgets'
import SideLink from './side_link.vue'
import '../../assets/styles/shared.css'
</script>

<template>
  <VBox class="rail" :class="{ slim: compact }">
    <ScrollArea height="0" flex="1">
      <VBox class="links">
        <SideLink id="home" icon="home" label="首页" :chosen="route == 'home'"/>
        <SideLink id="daily" icon="daily" label="每日推荐" :chosen="route == 'daily'"/>
        <SideLink id="mix" icon="mix" label="推荐歌曲" :chosen="route == 'mix' || route == 'radio'"/>
        <VBox class="rule divider"/>
        <SideLink id="favorites" icon="favorites" label="我喜欢" :chosen="route == 'favorites'"/>
        <SideLink id="recent" icon="recent" label="最近播放" :chosen="route == 'recent'"/>
        <SideLink id="albums" icon="albums" label="收藏的专辑" :chosen="route == 'albums' || route == 'album'"/>
      </VBox>
    </ScrollArea>
    <HBox class="touch theme" :title="compact ? (dark ? '浅色模式' : '深色模式') : ''" :class="{ small: compact }"
          @click="toggle_theme()">
      <VBox class="icon">
        <Glyph :name="dark ? 'sun' : 'moon'" :active="false"/>
      </VBox>
      <Label class="left" size="14" v-show="!compact">{{ dark ? '浅色模式' : '深色模式' }}</Label>
    </HBox>
    <SideLink id="account" icon="settings" label="账号与设置" :chosen="route == 'account'"/>
  </VBox>
</template>

<style scoped>
.rail {
  flex: 1;
  padding: 18px 10px 10px 16px;
  gap: 5px;
}

.slim {
  padding: 14px 14px 8px 12px;
}

.links {
  gap: 5px;
}

.divider {
  margin: 11px 12px;
}

.theme {
  padding: 0px 13px;
  gap: 12px;
  height: 44px;
  flex: 0;
}

.small {
  padding: 0px 4px 0px 7px;
}
</style>
