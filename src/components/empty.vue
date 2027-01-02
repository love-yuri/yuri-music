<script setup lang="ts">
import {OrbitArt} from '@app/music.scenery'
import {Glyph} from '@app/music.widgets'
import {navigate, login_needed, retry, notice, busy, route} from '@app/music'
import '../assets/styles/shared.css'
</script>

<template>
  <VBox class="empty">
    <Layers height="108" flex="0">
      <OrbitArt :large="false" :loading="busy"/>
      <HBox class="justify-center">
        <VBox width="31" flex="0">
          <Glyph :name="route == 'radio' ? 'wave' : route == 'album' ? 'albums' : route" :active="true"/>
        </VBox>
      </HBox>
    </Layers>
    <Label class="prompt" role="Title" v-if="busy">正在加载…</Label>
    <VBox v-else-if="login_needed" class="actions">
      <Label class="prompt" role="Title">{{
        route == 'daily' ? '登录后获取今天的推荐歌曲' : route == 'albums' ? '登录后同步你收藏的专辑' : route ==
        'favorites' ? '登录后同步你喜欢的歌曲' : '登录 QQ 音乐，听为你推荐的歌'
        }}</Label>
      <HBox flex="0" height="40" class="justify-center">
        <Button variant="Primary" width="132" class="primary" @click="navigate('account')">扫码登录</Button>
      </HBox>
    </VBox>
    <VBox v-else-if="notice != ''" class="actions">
      <Label class="prompt" role="Title">{{ notice }}</Label>
      <HBox flex="0" height="40" class="justify-center">
        <Button class="secondary" width="112" @click="retry()">重试</Button>
      </HBox>
    </VBox>
    <VBox v-else class="actions">
      <Label class="prompt" role="Title">{{
        route == 'recent' ? '还没有听过的歌曲' : route == 'albums' ? '还没有收藏的专辑' : '暂时没有歌曲'
        }}</Label>
      <HBox flex="0" height="40" class="justify-center">
        <Button class="secondary" width="125" @click="navigate('home')">去首页听歌</Button>
      </HBox>
    </VBox>
  </VBox>
</template>

<style scoped>
.empty {
  justify-content: center;
  gap: 8px;
}

.actions {
  gap: 14px;
  height: 94px;
  flex: 0;
}

.prompt {
  font-size: 17px;
  height: 36px;
  flex: 0;
  text-align: center;
}
</style>
