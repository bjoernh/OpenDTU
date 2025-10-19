export interface HttpPushConfig {
    httppush_enabled: boolean;
    httppush_url: string;
    httppush_auth_token: string;
    httppush_auth_header: string;
    httppush_publish_interval: number;
    httppush_retry_attempts: number;
    httppush_request_timeout: number;
}
