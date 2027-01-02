<script setup lang="ts">
import {greeting, calendar, navigate, highlights, narrow} from '@app/music'
import {Scene} from '@app/music.scenery'
import SongRow from '../components/song_row.vue'
import '../assets/styles/shared.css'
</script>

<template>
  <ScrollArea>
    <VBox class="arrive home">
      <Label class="header" role="Title">{{ greeting }}</Label>
      <Label class="subtitle" role="Caption">发现适合现在聆听的音乐</Label>
      <Layers class="tile panorama" @click="navigate('daily')">
        <Scene name="daily"/>
        <VBox class="hero pointer-events-none">
          <Label class="date">{{ calendar }}</Label>
          <Label class="daily" role="Title">每日推荐</Label>
          <VBox class="spacer"/>
          <HBox height="37" flex="0">
            <VBox class="listen"><Label class="listen-text">听今日精选</Label></VBox>
            <VBox flex="1"/>
          </HBox>
        </VBox>
      </Layers>
      <Layers class="tile options" @click="navigate('mix')">
        <Scene name="mix"/>
        <VBox class="feature pointer-events-none" :class="{ tight: narrow }">
          <Label class="feature-title">推荐歌曲</Label>
          <Label class="feature-sub">个性推荐与刷歌，随心切换</Label>
        </VBox>
      </Layers>
      <HBox class="recent">
        <Label class="section" role="Title" width="138">最近播放</Label>
        <VBox flex="1"/>
        <Button variant="Ghost" class="inline" @click="navigate('recent')">查看全部</Button>
      </HBox>
      <Label v-if="highlights.length == 0" class="subtitle" role="Caption">听过的歌曲会出现在这里</Label>
      <SongRow v-for="item in highlights" :key="item.mid" :track="item"/>
    </VBox>
  </ScrollArea>
</template>

<style scoped src="../assets/styles/home.css"/>
