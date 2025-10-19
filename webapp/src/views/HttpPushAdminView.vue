<template>
    <BasePage :title="$t('httppushadmin.HttpPushSettings')" :isLoading="dataLoading">
        <BootstrapAlert
            v-model="alert.show"
            dismissible
            :variant="alert.type"
            :auto-dismiss="alert.type != 'success' ? 0 : 5000"
        >
            {{ alert.message }}
        </BootstrapAlert>

        <form @submit="saveHttpPushConfig">
            <CardElement :text="$t('httppushadmin.HttpPushConfiguration')" textVariant="text-bg-primary">
                <InputElement
                    :label="$t('httppushadmin.Enabled')"
                    v-model="httpPushConfigList.enabled"
                    type="checkbox"
                    wide
                />

                <InputElement
                    :label="$t('httppushadmin.EndpointUrl')"
                    v-model="httpPushConfigList.url"
                    type="url"
                    maxlength="255"
                    :tooltip="$t('httppushadmin.EndpointUrlHint')"
                />

                <InputElement
                    :label="$t('httppushadmin.ApiToken')"
                    v-model="httpPushConfigList.token"
                    type="password"
                    maxlength="255"
                    :tooltip="$t('httppushadmin.ApiTokenHint')"
                />

                <InputElement
                    :label="$t('httppushadmin.PushInterval')"
                    v-model="httpPushConfigList.push_interval"
                    type="number"
                    min="10"
                    max="86400"
                    :postfix="$t('httppushadmin.Seconds')"
                    :tooltip="$t('httppushadmin.PushIntervalHint')"
                />

                <InputElement
                    :label="$t('httppushadmin.RetryAttempts')"
                    v-model="httpPushConfigList.retry_attempts"
                    type="number"
                    min="0"
                    max="10"
                    :tooltip="$t('httppushadmin.RetryAttemptsHint')"
                />

                <InputElement
                    :label="$t('httppushadmin.Timeout')"
                    v-model="httpPushConfigList.timeout"
                    type="number"
                    min="1000"
                    max="30000"
                    :postfix="$t('httppushadmin.Milliseconds')"
                    :tooltip="$t('httppushadmin.TimeoutHint')"
                />

                <div class="row mb-3">
                    <div class="col-sm-12">
                        <button type="button" class="btn btn-secondary" @click="testConnection">
                            {{ $t('httppushadmin.TestConnection') }}
                        </button>
                    </div>
                </div>
            </CardElement>

            <FormFooter @reload="getHttpPushConfig" />
        </form>
    </BasePage>
</template>

<script lang="ts">
import BasePage from '@/components/BasePage.vue';
import BootstrapAlert from '@/components/BootstrapAlert.vue';
import CardElement from '@/components/CardElement.vue';
import FormFooter from '@/components/FormFooter.vue';
import InputElement from '@/components/InputElement.vue';
import { defineComponent } from 'vue';
import axios from 'axios';

export default defineComponent({
    name: 'HttpPushAdminView',
    components: {
        BasePage,
        BootstrapAlert,
        CardElement,
        FormFooter,
        InputElement,
    },
    data() {
        return {
            dataLoading: false,
            alert: {
                show: false,
                type: 'info',
                message: '',
            },
            httpPushConfigList: {
                enabled: false,
                url: '',
                token: '',
                push_interval: 30,
                retry_attempts: 3,
                timeout: 5000,
            },
        };
    },
    mounted() {
        this.getHttpPushConfig();
    },
    methods: {
        async getHttpPushConfig() {
            this.dataLoading = true;
            try {
                const response = await axios.get('/api/httppush/config');
                this.httpPushConfigList = response.data;
            } catch (error) {
                this.alert.type = 'danger';
                this.alert.message = this.$t('httppushadmin.LoadConfigError');
                this.alert.show = true;
                console.error(error);
            } finally {
                this.dataLoading = false;
            }
        },
        async saveHttpPushConfig(event: Event) {
            event.preventDefault();
            this.dataLoading = true;

            try {
                await axios.post('/api/httppush/config', this.httpPushConfigList);
                this.alert.type = 'success';
                this.alert.message = this.$t('httppushadmin.ConfigSaved');
                this.alert.show = true;
            } catch (error) {
                this.alert.type = 'danger';
                this.alert.message = this.$t('httppushadmin.SaveConfigError');
                this.alert.show = true;
                console.error(error);
            } finally {
                this.dataLoading = false;
            }
        },
        async testConnection() {
            // In a real implementation, we would test the connection here
            // For now, just show a message that it's being implemented
            this.alert.type = 'info';
            this.alert.message = this.$t('httppushadmin.ConnectionTestNotImplemented');
            this.alert.show = true;
        },
    },
});
</script>
