#include "rabbitstudio/platforms/provider_registry.hpp"

namespace rabbitstudio {

ProviderRegistry ProviderRegistry::load_test_registry() {
    ProviderRegistry registry;
    registry.providers_ = {
        {"twitch", "Twitch", "https://www.twitch.tv", ProviderStatus::Active, ProviderAuthMode::OAuthPkce,
         "https://id.twitch.tv/oauth2/authorize", {"stream", "recording-upload"}},
        {"youtube", "YouTube Live", "https://www.youtube.com/live", ProviderStatus::Active,
         ProviderAuthMode::OAuthPkce, "https://accounts.google.com/o/oauth2/v2/auth", {"stream", "upload"}},
        {"kick", "Kick", "https://kick.com", ProviderStatus::Active, ProviderAuthMode::StreamKey, {},
         {"stream"}},
        {"prime-video", "Prime Video", "https://www.primevideo.com", ProviderStatus::Unverified,
         ProviderAuthMode::ManualReview, {}, {"watch"}},
        {"rumble", "Rumble", "https://rumble.com", ProviderStatus::Active, ProviderAuthMode::StreamKey, {},
         {"stream"}},
        {"facebook-live", "Facebook Live", "https://www.facebook.com/live", ProviderStatus::Unverified,
         ProviderAuthMode::ManualReview, {}, {"stream"}},
        {"medal", "Medal", "https://medal.tv", ProviderStatus::Unverified, ProviderAuthMode::ManualReview, {},
         {"recording-import", "local-clip-trigger", "browser-account-handoff"}},
        {"soop-korea", "SOOP Korea", "https://sooplive.co.kr", ProviderStatus::Active,
         ProviderAuthMode::ManualReview, {}, {"stream"}},
        {"tiktok-live", "TikTok Live", "https://www.tiktok.com/live", ProviderStatus::Unverified,
         ProviderAuthMode::ManualReview, {}, {"stream"}},
        {"openrec", "OPENREC", "https://www.openrec.tv", ProviderStatus::Active, ProviderAuthMode::ManualReview,
         {}, {"stream"}},
        {"nimo-tv", "NimoTV", "https://www.nimo.tv", ProviderStatus::Active, ProviderAuthMode::ManualReview, {},
         {"stream"}},
        {"rooter", "Rooter", "https://www.rooter.gg", ProviderStatus::Active, ProviderAuthMode::ManualReview, {},
         {"stream"}},
        {"vaughn-live", "Vaughn Live", "https://vaughn.live", ProviderStatus::Active,
         ProviderAuthMode::ManualReview, {}, {"stream"}},
        {"younow", "YouNow", "https://www.younow.com", ProviderStatus::Active, ProviderAuthMode::ManualReview, {},
         {"stream"}},
        {"picarto", "Picarto", "https://picarto.tv", ProviderStatus::Active, ProviderAuthMode::ManualReview, {},
         {"stream"}},
        {"bigo-live", "BIGO LIVE", "https://www.bigo.tv", ProviderStatus::Active,
         ProviderAuthMode::ManualReview, {}, {"stream"}},
        {"douyu", "Douyu", "https://www.douyu.com", ProviderStatus::Active, ProviderAuthMode::ManualReview, {},
         {"stream"}},
        {"zhanqi", "Zhanqi", "https://www.zhanqi.tv", ProviderStatus::Active, ProviderAuthMode::ManualReview, {},
         {"stream"}},
        {"huya", "Huya", "https://www.huya.com", ProviderStatus::Active, ProviderAuthMode::ManualReview, {},
         {"stream"}},
        {"yy", "YY", "https://www.yy.com", ProviderStatus::Active, ProviderAuthMode::ManualReview, {}, {"stream"}},
        {"bilibili-live", "Bilibili Live", "https://live.bilibili.com", ProviderStatus::Active,
         ProviderAuthMode::ManualReview, {}, {"stream"}},
        {"17live", "17LIVE", "https://jp.17.live", ProviderStatus::Active, ProviderAuthMode::ManualReview, {},
         {"stream"}},
        {"mixch", "MixChannel", "https://mixch.tv", ProviderStatus::Active, ProviderAuthMode::ManualReview, {},
         {"stream"}},
        {"piczel", "Piczel", "https://piczel.tv/streams", ProviderStatus::Active,
         ProviderAuthMode::ManualReview, {}, {"stream"}},
        {"restream", "Restream.io", "https://restream.io", ProviderStatus::Unverified,
         ProviderAuthMode::ManualReview, {}, {"stream", "multi-output"}},
        {"chzzk", "CHZZK", "https://chzzk.naver.com", ProviderStatus::Unverified,
         ProviderAuthMode::ManualReview, {}, {"stream"}},
        {"loco", "LOCO", "https://getloconow.com", ProviderStatus::Unverified,
         ProviderAuthMode::ManualReview, {}, {"stream"}},
        {"lang-live", "LANG LIVE", "https://lang.live", ProviderStatus::Unverified,
         ProviderAuthMode::ManualReview, {}, {"stream"}},
        {"x-live", "X Live", "https://x.com/i/broadcasts", ProviderStatus::Unverified,
         ProviderAuthMode::ManualReview, {}, {"stream"}},
        {"likee", "Likee", "https://likee.video", ProviderStatus::Unverified,
         ProviderAuthMode::ManualReview, {}, {"stream"}},
        {"douyin", "Douyin", "https://live.douyin.com", ProviderStatus::Unverified,
         ProviderAuthMode::ManualReview, {}, {"stream"}},
        {"on-live", "ON Live", "https://onlive.vn", ProviderStatus::Unverified,
         ProviderAuthMode::ManualReview, {}, {"stream"}},
        {"niconico", "niconico", "https://live.nicovideo.jp", ProviderStatus::Unverified,
         ProviderAuthMode::ManualReview, {}, {"stream"}},
    };
    return registry;
}

Result<ProviderDescriptor> ProviderRegistry::find(std::string_view id) const {
    for (const auto& provider : providers_) {
        if (provider.id == id && provider.status == ProviderStatus::Active) {
            return provider;
        }
    }
    return Error{ErrorCode::NotFound, "Provider is not an active connector candidate"};
}

}  // namespace rabbitstudio
