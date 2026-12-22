/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/gpu/CudaDevice.h>
#include <moya/tests/cuda/support/Cuda.h>
#include <moya/tests/support/cases/Sessions.h>

#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing::cuda {
namespace {

// the session's cases, run on the GPU, where each session is compared with renders on the GPU

BOOST_AUTO_TEST_SUITE(moya_cuda_session)

BOOST_AUTO_TEST_CASE(moya_cuda_session_unedited_ends_where_a_render_does_test) {
    device::CpuDevice host;
    cases::sessions::unedited(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_session_each_kind_of_edit_ends_where_a_fresh_render_does_test) {
    device::CpuDevice host;
    cases::sessions::eachKindOfEdit(*opened(host));
}

/**
 * A session that is guided, walks caustics and disperses light, edited after its first pass,
 * ends on the bytes of a fresh render of the edited scene.
 *
 * Covers the base: fbd7b283 made the guiding field again at each build. Checked by keeping the
 * field across a build in Sampling::build(), which fails this case for every edit.
 **/
BOOST_AUTO_TEST_CASE(moya_cuda_session_a_guided_walked_and_dispersed_session_edited_ends_where_a_fresh_render_does_test) {
    device::CpuDevice host;
    cases::sessions::guidedWalkedDispersedEdited(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_session_makes_a_film_only_for_new_pixels_or_channels_test) {
    device::CpuDevice host;
    cases::sessions::filmForNewPixelsOrChannels(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_session_takes_every_batch_committed_between_passes_test) {
    device::CpuDevice host;
    cases::sessions::everyBatch(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_session_a_commit_during_a_pass_waits_for_its_end_test) {
    device::CpuDevice host;
    cases::sessions::commitDuringAPass(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_session_an_edit_drops_the_pass_in_progress_test) {
    device::CpuDevice host;
    cases::sessions::editDropsAPass(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_session_a_build_keeps_what_its_edit_did_not_touch_test) {
    device::CpuDevice host;
    cases::sessions::buildKeepsTheUntouched(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_session_a_stopped_version_resumes_where_it_stopped_test) {
    device::CpuDevice host;
    cases::sessions::stoppedVersionResumes(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_session_takes_edits_while_it_renders_on_another_thread_test) {
    device::CpuDevice host;
    cases::sessions::editsFromAnotherThread(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_session_an_adaptive_session_edited_samples_every_pixel_again_test) {
    device::CpuDevice host;
    cases::sessions::adaptiveEdited(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_session_forgets_the_removals_it_built_past_test) {
    device::CpuDevice host;
    cases::sessions::forgetsRemovals(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_session_a_checkpoint_it_cannot_read_is_its_failure_test) {
    device::CpuDevice host;
    cases::sessions::unreadableCheckpoint(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_session_resumes_from_a_checkpoint_test) {
    device::CpuDevice host;
    cases::sessions::resumedFromACheckpoint(*opened(host));
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE(moya_cuda_session_pictures)

BOOST_AUTO_TEST_CASE(moya_cuda_session_pictures_come_before_the_last_pass_and_each_holds_more_test) {
    device::CpuDevice host;
    cases::sessions::picturesGrow(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_session_pictures_count_the_whole_passes_held_test) {
    device::CpuDevice host;
    cases::sessions::picturesCountWholePasses(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_session_pictures_after_an_edit_name_the_new_version_test) {
    device::CpuDevice host;
    cases::sessions::picturesAfterAnEdit(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_session_pictures_an_edit_drops_a_coarse_pass_test) {
    device::CpuDevice host;
    cases::sessions::editDropsACoarsePass(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_session_pictures_end_on_a_render_that_made_none_test) {
    device::CpuDevice host;
    cases::sessions::picturesEndOnARender(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_session_pictures_are_denoised_from_the_samples_set_test) {
    device::CpuDevice host;
    cases::sessions::denoisedFromTheSamplesSet(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_session_pictures_a_denoised_picture_is_nearer_the_converged_one_test) {
    device::CpuDevice host;
    cases::sessions::denoisedIsNearer(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_session_pictures_the_last_is_denoised_as_a_render_is_test) {
    device::CpuDevice host;
    cases::sessions::lastDenoisedAsARender(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_session_pictures_show_the_guides_test) {
    device::CpuDevice host;
    cases::sessions::picturesShowTheGuides(*opened(host));
}

BOOST_AUTO_TEST_CASE(moya_cuda_session_pictures_again_shows_the_latest_as_now_asked_test) {
    device::CpuDevice host;
    cases::sessions::againShowsTheLatest(*opened(host));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
};  // namespace v3d::moya::tracing::cuda
