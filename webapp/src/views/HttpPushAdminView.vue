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
                    :label="$t('httppushadmin.EnableHttpPush')"
                    v-model="httpPushConfigList.httppush_enabled"
                    type="checkbox"
                    wide
                />

                <div class="alert alert-secondary" role="alert" v-if="httpPushConfigList.httppush_enabled">
                    <b>{{ $t('httppushadmin.ConfigurationHint') }}</b><br />
                    {{ $t('httppushadmin.ConfigurationHintDetails') }}
                </div>
            </CardElement>

            <CardElement
                :text="$t('httppushadmin.EndpointConfiguration')"
                textVariant="text-bg-primary"
                add-space
                v-if="httpPushConfigList.httppush_enabled"
            >
                <InputElement
                    :label="$t('httppushadmin.TargetUrl')"
                    v-model="httpPushConfigList.httppush_url"
                    type="text"
                    maxlength="256"
                    :placeholder="$t('httppushadmin.TargetUrlHint')"
                    :tooltip="$t('httppushadmin.TargetUrlTooltip')"
                />

                <InputElement
                    :label="$t('httppushadmin.PublishInterval')"
                    v-model="httpPushConfigList.httppush_publish_interval"
                    type="number"
                    min="5"
                    max="3600"
                    :postfix="$t('httppushadmin.Seconds')"
                    :tooltip="$t('httppushadmin.PublishIntervalTooltip')"
                />
            </CardElement>

            <CardElement
                :text="$t('httppushadmin.Authentication')"
                textVariant="text-bg-primary"
                add-space
                v-if="httpPushConfigList.httppush_enabled"
            >
                <InputElement
                    :label="$t('httppushadmin.AuthToken')"
                    v-model="httpPushConfigList.httppush_auth_token"
                    type="password"
                    maxlength="128"
                    :placeholder="$t('httppushadmin.AuthTokenHint')"
                    :tooltip="$t('httppushadmin.AuthTokenTooltip')"
                />

                <InputElement
                    :label="$t('httppushadmin.AuthHeader')"
                    v-model="httpPushConfigList.httppush_auth_header"
                    type="text"
                    maxlength="64"
                    :placeholder="$t('httppushadmin.AuthHeaderHint')"
                    :tooltip="$t('httppushadmin.AuthHeaderTooltip')"
                />

                <div class="alert alert-info" role="alert">
                    <small>
                        <b>{{ $t('httppushadmin.AuthenticationNote') }}</b><br />
                        {{ $t('httppushadmin.AuthenticationNoteDetails') }}
                    </small>
                </div>
            </CardElement>

            <CardElement
                :text="$t('httppushadmin.AdvancedSettings')"
                textVariant="text-bg-primary"
                add-space
                v-if="httpPushConfigList.httppush_enabled"
            >
                <InputElement
                    :label="$t('httppushadmin.RetryAttempts')"
                    v-model="httpPushConfigList.httppush_retry_attempts"
                    type="number"
                    min="0"
                    max="10"
                    :tooltip="$t('httppushadmin.RetryAttemptsTooltip')"
                />

                <InputElement
                    :label="$t('httppushadmin.RequestTimeout')"
                    v-model="httpPushConfigList.httppush_request_timeout"
                    type="number"
                    min="1000"
                    max="60000"
                    :postfix="$t('httppushadmin.Milliseconds')"
                    :tooltip="$t('httppushadmin.RequestTimeoutTooltip')"
                />

                <div class="alert alert-warning" role="alert">
                    <small>
                        <b>{{ $t('httppushadmin.PerformanceNote') }}</b><br />
                        {{ $t('httppushadmin.PerformanceNoteDetails') }}
                    </small>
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
import type { AlertResponse } from '@/types/AlertResponse';
import type { HttpPushConfig } from '@/types/HttpPushConfig';
import { authHeader, handleResponse } from '@/utils/authentication';
import { defineComponent } from 'vue';

export default defineComponent({
    components: {
        BasePage,
        BootstrapAlert,
        CardElement,
        FormFooter,
        InputElement,
    },
    data() {
        return {
            dataLoading: true,
            httpPushConfigList: {} as HttpPushConfig,
            alert: {} as AlertResponse,
        };
    },
    created() {
        this.getHttpPushConfig();
    },
    methods: {
        getHttpPushConfig() {
            this.dataLoading = true;
            fetch('/api/httppush/config', { headers: authHeader() })
                .then((response) => handleResponse(response, this.$emitter, this.$router))
                .then((data) => {
                    this.httpPushConfigList = data;
                    this.dataLoading = false;
                });
        },
        saveHttpPushConfig(e: Event) {
            e.preventDefault();

            const formData = new FormData();
            formData.append('data', JSON.stringify(this.httpPushConfigList));

            fetch('/api/httppush/config', {
                method: 'POST',
                headers: authHeader(),
                body: formData,
            })
                .then((response) => handleResponse(response, this.$emitter, this.$router))
                .then((response) => {
                    this.alert.message = this.$t('apiresponse.' + response.code, response.param);
                    this.alert.type = response.type;
                    this.alert.show = true;
                });
        },
    },
});
</script>
