<script setup lang="ts">
const props = defineProps<{ caption: string; value: string }>()
</script>

<template>
  <VBox width="0" flex="1">
    <Label role="Caption" class="caption">{{ props.caption }}</Label>
    <Label role="Title" class="value">{{ props.value }}</Label>
  </VBox>
</template>

<style scoped>
.caption {
  height: 24px;
  flex: 0;
  font-size: 12px;
  text-align: center;
}

.value {
  height: 32px;
  flex: 0;
  font-size: 19px;
  font-weight: bold;
  text-align: center;
}
</style>
