<script setup lang="ts">
import {TitleAvatar, Collapse} from '@app/music.widgets'
import {nickname, navigate, detail, open_detail} from '@app/music'
</script>

<template>
  <HBox class="toolbar">
    <HBox v-show="!detail" class="profile" @click="navigate('account')">
      <TitleAvatar/>
      <Label class="nickname" role="Title">{{ nickname }}</Label>
    </HBox>
    <VBox v-show="detail" width="34" flex="0">
      <Collapse @click="open_detail()"/>
    </VBox>
  </HBox>
</template>

<style scoped>
.toolbar {
  height: 32px;
  flex: 0;
  align-items: center;
}

.profile {
  height: 28px;
  gap: 8px;
  align-items: center;
}

.nickname {
  font-size: 17px;
  text-align: left;
}
</style>
