<script setup lang="ts">
import {quality} from '@app/music'
</script>

<template>
  <VBox class="badge">
    <Label v-if="quality == 'SQ'" class="text sq">SQ</Label>
    <Label v-else-if="quality == 'HQ'" class="text hq">HQ</Label>
    <Label v-else class="text normal">标准</Label>
  </VBox>
</template>

<style scoped>
.badge {
  width: 46px;
  height: 23px;
  flex: 0;
}

.text {
  font-size: 12px;
  text-align: center;
  border-radius: 6px;
  height: 23px;
}

.normal {
  border: 1px solid #a198b46a;
  background-color: #9487ac14;
}

.hq {
  border: 1px solid #4ba8d9a0;
  color: #226683;
  background-color: #4ba8d920;
  padding-top: 3px;
}

.sq {
  border: 1px solid #e79a4aa0;
  color: #945014;
  background-color: #e79a4a20;
  padding-top: 3px;
}

@media (prefers-color-scheme: dark) {
  .hq {
    color: #a3d4f4;
  }

  .sq {
    color: #ffcd98;
  }
}
</style>
