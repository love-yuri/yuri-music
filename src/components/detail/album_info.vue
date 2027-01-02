<script setup lang="ts">
import {frame, AlbumText} from '@app/music.stage'
import {song, artist, album_name, fetching} from '@app/music'
</script>

<template>
  <VBox :height="frame.info" flex="0">
    <VBox :height="frame.info * 0.54" flex="0">
      <AlbumText :heading="true" :size="frame.title" :text="fetching ? '正在加载歌曲…' : song"/>
    </VBox>
    <VBox :height="frame.info * 0.02" flex="0"/>
    <VBox :height="frame.info * 0.44" flex="0">
      <AlbumText :heading="false" :size="frame.caption"
                 :text="fetching ? '' : album_name == '' ? artist : artist == '' ? album_name : artist + '  ·  ' + album_name"/>
    </VBox>
  </VBox>
</template>
