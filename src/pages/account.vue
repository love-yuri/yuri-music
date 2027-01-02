<script setup lang="ts">
import {LoginCode, ProfilePhoto} from '@app/music.widgets'
import {signed_in, login_status, nickname, qr_hint, new_qr, logout, monitor, reconnect} from '@app/music'
import '../assets/styles/shared.css'
</script>

<template>
  <ScrollArea>
    <VBox class="arrive">
      <Label class="header" role="Title">账号与设置</Label>
      <Label class="subtitle" role="Caption">QQ 音乐</Label>
      <VBox class="profile" v-if="signed_in">
        <HBox class="centered" height="96" flex="0">
          <VBox width="96" flex="0">
            <ProfilePhoto/>
          </VBox>
        </HBox>
        <Label role="Title" class="center-name">{{ nickname }}</Label>
        <Label class="secondary-text" height="24" flex="0">{{ login_status }}</Label>
        <HBox class="centered" height="40" flex="0">
          <Button class="secondary" width="116" @click="reconnect()">同步账号</Button>
          <Button class="secondary" width="116" @click="logout()">退出登录</Button>
        </HBox>
      </VBox>
      <VBox v-else class="profile">
        <Label role="Title" class="center-name">扫码登录</Label>
        <HBox class="centered" height="198" flex="0">
          <VBox class="qr">
            <LoginCode/>
          </VBox>
        </HBox>
        <Label class="secondary-text" height="30" flex="0">{{ qr_hint != '' ? qr_hint : login_status }}</Label>
        <HBox class="centered" height="40" flex="0">
          <Button class="secondary" width="124" @click="new_qr()">刷新二维码</Button>
        </HBox>
      </VBox>
      <VBox class="rule"/>
      <HBox class="bench">
        <Label flex="1" class="left" role="Body">渲染性能</Label>
        <Button class="secondary" width="124" @click="monitor()">打开监测窗口</Button>
      </HBox>
    </VBox>
  </ScrollArea>
</template>

<style scoped>
.profile {
  padding: 36px 0px;
  gap: 15px;
}

.centered {
  justify-content: center;
  gap: 12px;
}

.center-name {
  font-weight: bold;
  font-size: 22px;
  height: 36px;
  flex: 0;
  text-align: center;
}

.qr {
  width: 198px;
  flex: 0;
  border-radius: 16px;
  padding: 14px;
  background-color: #ffffff;
}

.bench {
  height: 40px;
  flex: 0;
  margin: 18px 0px;
}
</style>
