<script setup lang="ts">
import {OrbitArt} from '@app/music.scenery'
import {SwipeCover, FavoriteButton, RefreshButton, Glyph, PlayButton, SkipButton} from '@app/music.widgets'
import {
  route, navigate, radio_title, radio_artist, radio_album, radio_mid, radio_cover, radio_current,
  playing, buffering, busy, short_window, radio_next, radio_play, radio_previous, feedback_pending,
  dislike, toggle_favorite, notice, retry, login_needed
} from '@app/music'
import Empty from '../components/empty.vue'
import '../assets/styles/shared.css'
</script>

<template>
  <VBox class="arrive">
    <HBox class="mode-bar">
      <VBox width="36" flex="0"/>
      <VBox width="0" flex="1"/>
      <VBox class="modes">
        <Layers height="36" flex="1">
          <HBox class="rail pointer-events-none">
            <VBox class="indicator" :class="{ shifted: route == 'radio' }"/>
          </HBox>
          <HBox class="rail">
            <VBox class="mode" @click="navigate('mix')">
              <Label class="tab" :class="{ 'active-ink': route == 'mix' }">推荐歌曲</Label>
            </VBox>
            <VBox class="mode" @click="navigate('radio')">
              <Label class="tab" :class="{ 'active-ink': route == 'radio' }">刷歌</Label>
            </VBox>
          </HBox>
        </Layers>
      </VBox>
      <VBox width="0" flex="1"/>
      <VBox class="action-slot">
        <RefreshButton v-if="!login_needed" :busy="busy && radio_mid == ''" @click="retry()"/>
      </VBox>
    </HBox>
    <Layers height="0" flex="1">
      <Empty v-if="radio_mid == '' || login_needed"/>
      <VBox v-else class="deck" :class="{ short: short_window }">
        <Layers height="0" flex="1">
          <OrbitArt :large="true" :loading="false"/>
          <SwipeCover :mid="radio_cover" @click="radio_play()" @previous="radio_previous()" @next="radio_next()"/>
        </Layers>
        <VBox class="info" :class="{ concise: short_window }">
          <Label role="Title" class="track-name" :class="{ smaller: short_window }">{{ radio_title }}</Label>
          <Label role="Caption" class="singer">{{ radio_album == '' || radio_album == radio_title ? radio_artist :
            radio_artist + '  ·  ' + radio_album }}</Label>
        </VBox>
        <HBox class="actions" :class="{ close: short_window }">
          <VBox class="action-slot">
            <VBox class="reject" :class="{ pending: feedback_pending }"
                  :title="feedback_pending ? '正在反馈…' : '不喜欢，减少类似推荐'" @click="dislike()">
              <Glyph name="dislike" :active="feedback_pending"/>
            </VBox>
          </VBox>
          <VBox class="step" title="上一首">
            <SkipButton :previous="true" :large="true" @click="radio_previous()"/>
          </VBox>
          <VBox class="play" :title="playing && radio_current ? '暂停' : '播放'">
            <PlayButton :playing="playing && radio_current" :loading="buffering && radio_current"
                        :large="true" @click="radio_play()"/>
          </VBox>
          <VBox class="step" title="下一首">
            <SkipButton :previous="false" :large="true" @click="radio_next()"/>
          </VBox>
          <VBox class="action-slot">
            <FavoriteButton :mid="radio_mid" @click="toggle_favorite(radio_mid)"/>
          </VBox>
        </HBox>
        <Button v-if="notice != ''" variant="Ghost" height="26" flex="0" @click="retry()">{{ notice }}</Button>
      </VBox>
    </Layers>
  </VBox>
</template>

<style scoped src="../assets/styles/radio.css"/>
