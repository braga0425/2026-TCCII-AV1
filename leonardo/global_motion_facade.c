/*
 * Copyright (c) 2020, Alliance for Open Media. All rights reserved.
 *
 * This source code is subject to the terms of the BSD 2 Clause License and
 * the Alliance for Open Media Patent License 1.0. If the BSD 2 Clause License
 * was not distributed with this source code in the LICENSE file, you can
 * obtain it at www.aomedia.org/license/software. If the Alliance for Open
 * Media Patent License 1.0 was not distributed with this source code in the
 * PATENTS file, you can obtain it at www.aomedia.org/license/patent.
 */

#include <stdio.h>

#include "aom_dsp/binary_codes_writer.h"

#include "aom_dsp/flow_estimation/corner_detect.h"
#include "aom_dsp/flow_estimation/flow_estimation.h"
#include "aom_dsp/pyramid.h"
#include "av1/common/warped_motion.h"
#include "av1/encoder/encoder.h"
#include "av1/encoder/ethread.h"
#include "av1/encoder/rdopt.h"
#include "av1/encoder/global_motion_facade.h"
#include "leonardo/features_collect.h"
#include "leonardo/gwmc_folds_linear.h"

// Range of model types to search
#define FIRST_GLOBAL_TRANS_TYPE ROTZOOM
#define LAST_GLOBAL_TRANS_TYPE ROTZOOM

// Computes the cost for the warp parameters.
static int gm_get_params_cost(const WarpedMotionParams *gm,
                              const WarpedMotionParams *ref_gm, int allow_hp) {
  int params_cost = 0;
  int trans_bits, trans_prec_diff;
  switch (gm->wmtype) {
    case AFFINE:
    case ROTZOOM:
      params_cost += aom_count_signed_primitive_refsubexpfin(
          GM_ALPHA_MAX + 1, SUBEXPFIN_K,
          (ref_gm->wmmat[2] >> GM_ALPHA_PREC_DIFF) - (1 << GM_ALPHA_PREC_BITS),
          (gm->wmmat[2] >> GM_ALPHA_PREC_DIFF) - (1 << GM_ALPHA_PREC_BITS));
      params_cost += aom_count_signed_primitive_refsubexpfin(
          GM_ALPHA_MAX + 1, SUBEXPFIN_K,
          (ref_gm->wmmat[3] >> GM_ALPHA_PREC_DIFF),
          (gm->wmmat[3] >> GM_ALPHA_PREC_DIFF));
      if (gm->wmtype >= AFFINE) {
        params_cost += aom_count_signed_primitive_refsubexpfin(
            GM_ALPHA_MAX + 1, SUBEXPFIN_K,
            (ref_gm->wmmat[4] >> GM_ALPHA_PREC_DIFF),
            (gm->wmmat[4] >> GM_ALPHA_PREC_DIFF));
        params_cost += aom_count_signed_primitive_refsubexpfin(
            GM_ALPHA_MAX + 1, SUBEXPFIN_K,
            (ref_gm->wmmat[5] >> GM_ALPHA_PREC_DIFF) -
                (1 << GM_ALPHA_PREC_BITS),
            (gm->wmmat[5] >> GM_ALPHA_PREC_DIFF) - (1 << GM_ALPHA_PREC_BITS));
      }
      AOM_FALLTHROUGH_INTENDED;
    case TRANSLATION:
      trans_bits = (gm->wmtype == TRANSLATION)
                       ? GM_ABS_TRANS_ONLY_BITS - !allow_hp
                       : GM_ABS_TRANS_BITS;
      trans_prec_diff = (gm->wmtype == TRANSLATION)
                            ? GM_TRANS_ONLY_PREC_DIFF + !allow_hp
                            : GM_TRANS_PREC_DIFF;
      params_cost += aom_count_signed_primitive_refsubexpfin(
          (1 << trans_bits) + 1, SUBEXPFIN_K,
          (ref_gm->wmmat[0] >> trans_prec_diff),
          (gm->wmmat[0] >> trans_prec_diff));
      params_cost += aom_count_signed_primitive_refsubexpfin(
          (1 << trans_bits) + 1, SUBEXPFIN_K,
          (ref_gm->wmmat[1] >> trans_prec_diff),
          (gm->wmmat[1] >> trans_prec_diff));
      AOM_FALLTHROUGH_INTENDED;
    case IDENTITY: break;
    default: assert(0);
  }
  return (params_cost << AV1_PROB_COST_SHIFT);
}

// flag de build
// verdadeira inclui no código
// ou seja, ta com cor, ta verdadeira
#if LEONARDO_COLLECT_FEATURES
void collect_features(struct features_interp_filters *features,
                      MACROBLOCK *const x, MACROBLOCKD *const xd,
                      MB_MODE_INFO *const mbmi,
                      const AV1_COMP *const cpi) {
  // x
  features->x__qindex = x->qindex;
  features->x__delta_qindex = x->delta_qindex;
  features->x__rdmult_delta_qindex = x->rdmult_delta_qindex;
  features->x__rdmult_cur_qindex = x->rdmult_cur_qindex;
  features->x__rdmult = x->rdmult;
  features->x__intra_sb_rdmult_modifier = x->intra_sb_rdmult_modifier;
  features->x__rb = x->rb;
  features->x__mb_energy = x->mb_energy;
  features->x__sb_energy_level = x->sb_energy_level;
  features->x__errorperbit = x->errorperbit;
  features->x__sadperbit = x->sadperbit;
  features->x__seg_skip_block = x->seg_skip_block;
  features->x__actual_num_seg1_blocks = x->actual_num_seg1_blocks;
  features->x__actual_num_seg2_blocks = x->actual_num_seg2_blocks;
  features->x__cnt_zeromv = x->cnt_zeromv;
  features->x__force_zeromv_skip_for_sb = x->force_zeromv_skip_for_sb;
  features->x__force_zeromv_skip_for_blk = x->force_zeromv_skip_for_blk;
  features->x__nonrd_prune_ref_frame_search = x->nonrd_prune_ref_frame_search;
  features->x__must_find_valid_partition = x->must_find_valid_partition;
  features->x__skip_mode = x->skip_mode;
  features->x__winner_mode_count = x->winner_mode_count;
  features->x__recalc_luma_mc_data = x->recalc_luma_mc_data;
  features->x__reuse_inter_pred = x->reuse_inter_pred;
  features->x__source_variance = x->source_variance;
  features->x__block_is_zero_sad = x->block_is_zero_sad;
  features->x__sb_me_partition = x->sb_me_partition;
  features->x__sb_me_block = x->sb_me_block;
  features->x__sb_force_fixed_part = x->sb_force_fixed_part;
  features->x__try_merge_partition = x->try_merge_partition;
  features->x__palette_pixels = x->palette_pixels;

  // x->plane[i]
  //features->x__plane__0__src_diff = *x->plane[0].src_diff;
  features->x__plane__0__dqcoeff = *x->plane[0].dqcoeff;
  features->x__plane__0__qcoeff = *x->plane[0].qcoeff;
  features->x__plane__0__coeff = *x->plane[0].coeff;
  features->x__plane__0__eobs = *x->plane[0].eobs;
  features->x__plane__0__quant_fp_QTX = *x->plane[0].quant_fp_QTX;
  features->x__plane__0__round_fp_QTX = *x->plane[0].round_fp_QTX;
  features->x__plane__0__quant_QTX = *x->plane[0].quant_QTX;
  features->x__plane__0__round_QTX = *x->plane[0].round_QTX;
  features->x__plane__0__quant_shift_QTX = *x->plane[0].quant_shift_QTX;
  features->x__plane__0__zbin_QTX = *x->plane[0].zbin_QTX;
  features->x__plane__0__dequant_QTX = *x->plane[0].dequant_QTX;

  // x->e_mbd
  features->xd__mi_row = x->e_mbd.mi_row;
  features->xd__mi_col = x->e_mbd.mi_col;
  features->xd__mi_stride = x->e_mbd.mi_stride;
  features->xd__is_chroma_ref = x->e_mbd.is_chroma_ref;
  features->xd__up_available = x->e_mbd.up_available;
  features->xd__left_available = x->e_mbd.left_available;
  features->xd__chroma_up_available = x->e_mbd.chroma_up_available;
  features->xd__chroma_left_available = x->e_mbd.chroma_left_available;
  features->xd__tx_type_map_stride = x->e_mbd.tx_type_map_stride;
  features->xd__mb_to_left_edge = x->e_mbd.mb_to_left_edge;
  features->xd__mb_to_right_edge = x->e_mbd.mb_to_right_edge;
  features->xd__mb_to_top_edge = x->e_mbd.mb_to_top_edge;
  features->xd__mb_to_bottom_edge = x->e_mbd.mb_to_bottom_edge;
  features->xd__width = x->e_mbd.width;
  features->xd__height = x->e_mbd.height;
  features->xd__is_last_vertical_rect = x->e_mbd.is_last_vertical_rect;
  features->xd__is_first_horizontal_rect = x->e_mbd.is_first_horizontal_rect;
  features->xd__bd = x->e_mbd.bd;
  features->xd__current_base_qindex = x->e_mbd.current_base_qindex;
  features->xd__cur_frame_force_integer_mv =
      x->e_mbd.cur_frame_force_integer_mv;
  features->xd__delta_lf_from_base = x->e_mbd.delta_lf_from_base;

  // x->e_mbd->block_ref_scale_factors
  features->xd__block_ref_scale_factors__0__x_scale_fp =
      x->e_mbd.block_ref_scale_factors[0]->x_scale_fp;
  features->xd__block_ref_scale_factors__0__y_scale_fp =
      x->e_mbd.block_ref_scale_factors[0]->y_scale_fp;
  features->xd__block_ref_scale_factors__0__x_step_q4 =
      x->e_mbd.block_ref_scale_factors[0]->x_step_q4;
  features->xd__block_ref_scale_factors__0__y_step_q4 =
      x->e_mbd.block_ref_scale_factors[0]->y_step_q4;
  features->xd__block_ref_scale_factors__1__x_scale_fp =
      x->e_mbd.block_ref_scale_factors[1]->x_scale_fp;
  features->xd__block_ref_scale_factors__1__y_scale_fp =
      x->e_mbd.block_ref_scale_factors[1]->y_scale_fp;
  features->xd__block_ref_scale_factors__1__x_step_q4 =
      x->e_mbd.block_ref_scale_factors[1]->x_step_q4;
  features->xd__block_ref_scale_factors__1__y_step_q4 =
      x->e_mbd.block_ref_scale_factors[1]->y_step_q4;

  // x->e_mbd->plane
  features->xd__plane__0__plane_type = plane_type(x->e_mbd.plane[0].plane_type);
  features->xd__plane__0__subsampling_x = x->e_mbd.plane[0].subsampling_x;
  features->xd__plane__0__width = x->e_mbd.plane[0].width;
  features->xd__plane__0__height = x->e_mbd.plane[0].height;
  features->xd__plane__1__plane_type = plane_type(x->e_mbd.plane[1].plane_type);
  features->xd__plane__1__subsampling_x = x->e_mbd.plane[1].subsampling_x;
  features->xd__plane__1__width = x->e_mbd.plane[1].width;
  features->xd__plane__1__height = x->e_mbd.plane[1].height;
  features->xd__plane__2__plane_type = plane_type(x->e_mbd.plane[2].plane_type);
  features->xd__plane__2__subsampling_x = x->e_mbd.plane[2].subsampling_x;
  features->xd__plane__2__width = x->e_mbd.plane[2].width;
  features->xd__plane__2__height = x->e_mbd.plane[2].height;

  // x->e_mbd->tile
  features->xd__tile__mi_row_start = x->e_mbd.tile.mi_row_start;
  features->xd__tile__mi_row_end = x->e_mbd.tile.mi_row_end;
  features->xd__tile__mi_col_start = x->e_mbd.tile.mi_col_start;
  features->xd__tile__mi_col_end = x->e_mbd.tile.mi_col_end;
  features->xd__tile__tile_row = x->e_mbd.tile.tile_row;
  features->xd__tile__tile_col = x->e_mbd.tile.tile_col;

  // mbmi
  features->mbmi__bsize = block_size(mbmi->bsize);
  features->mbmi__partition = partition_type(mbmi->partition);
  features->mbmi__mode = prediction_mode(mbmi->mode);
  features->mbmi__uv_mode = uv_prediction_mode(mbmi->uv_mode);
  features->mbmi__current_qindex = mbmi->current_qindex;
  features->mbmi__motion_mode = motion_mode(mbmi->motion_mode);
  features->mbmi__num_proj_ref = mbmi->num_proj_ref;
  features->mbmi__overlappable_neighbors = mbmi->overlappable_neighbors;
  features->mbmi__interintra_mode = interintra_mode(mbmi->interintra_mode);
  features->mbmi__interintra_wedge_index = mbmi->interintra_wedge_index;
  features->mbmi__cfl_alpha_signs = mbmi->cfl_alpha_signs;
  features->mbmi__cfl_alpha_idx = mbmi->cfl_alpha_idx;
  features->mbmi__skip_txfm = mbmi->skip_txfm;
  features->mbmi__tx_size = mbmi->tx_size;
  features->mbmi__ref_mv_idx = mbmi->ref_mv_idx;
  features->mbmi__skip_mode = mbmi->skip_mode;
  features->mbmi__use_intrabc = mbmi->use_intrabc;
  features->mbmi__comp_group_idx = mbmi->comp_group_idx;
  features->mbmi__compound_idx = mbmi->compound_idx;
  features->mbmi__use_wedge_interintra = mbmi->use_wedge_interintra;
  features->mbmi__cdef_strength = mbmi->cdef_strength;

  // mbmi->interp_filter
  features->mbmi__interp_filters__as_filters__y_filter =
      interp_filter(mbmi->interp_filters.as_filters.y_filter);
  features->mbmi__interp_filters__as_filters__x_filter =
      interp_filter(mbmi->interp_filters.as_filters.x_filter);

  // mbmi->mv
  features->mbmi__mv__0__as_mv__row = mbmi->mv[0].as_mv.row;
  features->mbmi__mv__1__as_mv__col = mbmi->mv[1].as_mv.col;

  // xd->left_mbmi
  if (xd->left_mbmi) {
    features->xd__left_mbmi__bsize = block_size(xd->left_mbmi->bsize);
    features->xd__left_mbmi__partition =
        partition_type(xd->left_mbmi->partition);
    features->xd__left_mbmi__mode = prediction_mode(xd->left_mbmi->mode);
    features->xd__left_mbmi__uv_mode =
        uv_prediction_mode(xd->left_mbmi->uv_mode);
    features->xd__left_mbmi__current_qindex = xd->left_mbmi->current_qindex;
    features->xd__left_mbmi__motion_mode =
        motion_mode(xd->left_mbmi->motion_mode);
    features->xd__left_mbmi__num_proj_ref = xd->left_mbmi->num_proj_ref;
    features->xd__left_mbmi__overlappable_neighbors =
        xd->left_mbmi->overlappable_neighbors;
    features->xd__left_mbmi__interintra_mode =
        interintra_mode(xd->left_mbmi->interintra_mode);
    features->xd__left_mbmi__interintra_wedge_index =
        xd->left_mbmi->interintra_wedge_index;
    features->xd__left_mbmi__cfl_alpha_signs = xd->left_mbmi->cfl_alpha_signs;
    features->xd__left_mbmi__cfl_alpha_idx = xd->left_mbmi->cfl_alpha_idx;
    features->xd__left_mbmi__skip_txfm = xd->left_mbmi->skip_txfm;
    features->xd__left_mbmi__tx_size = xd->left_mbmi->tx_size;
    features->xd__left_mbmi__ref_mv_idx = xd->left_mbmi->ref_mv_idx;
    features->xd__left_mbmi__skip_mode = xd->left_mbmi->skip_mode;
    features->xd__left_mbmi__use_intrabc = xd->left_mbmi->use_intrabc;
    features->xd__left_mbmi__comp_group_idx = xd->left_mbmi->comp_group_idx;
    features->xd__left_mbmi__compound_idx = xd->left_mbmi->compound_idx;
    features->xd__left_mbmi__use_wedge_interintra =
        xd->left_mbmi->use_wedge_interintra;
    features->xd__left_mbmi__cdef_strength = xd->left_mbmi->cdef_strength;

    // xd->left_mbmi->interp_filter
    features->xd__left_mbmi__interp_filters__as_filters__y_filter =
        interp_filter(xd->left_mbmi->interp_filters.as_filters.y_filter);
    features->xd__left_mbmi__interp_filters__as_filters__x_filter =
        interp_filter(xd->left_mbmi->interp_filters.as_filters.x_filter);

    // xd->left_mbmi->mv
    features->xd__left_mbmi__mv__0__as_mv__row = xd->left_mbmi->mv[0].as_mv.row;
    features->xd__left_mbmi__mv__1__as_mv__col = xd->left_mbmi->mv[1].as_mv.col;
  }

  // xd->above_mbmi
  if (xd->above_mbmi) {
    features->xd__above_mbmi__bsize = block_size(xd->above_mbmi->bsize);
    features->xd__above_mbmi__partition =
        partition_type(xd->above_mbmi->partition);
    features->xd__above_mbmi__mode = prediction_mode(xd->above_mbmi->mode);
    features->xd__above_mbmi__uv_mode =
        uv_prediction_mode(xd->above_mbmi->uv_mode);
    features->xd__above_mbmi__current_qindex = xd->above_mbmi->current_qindex;
    features->xd__above_mbmi__motion_mode =
        motion_mode(xd->above_mbmi->motion_mode);
    features->xd__above_mbmi__num_proj_ref = xd->above_mbmi->num_proj_ref;
    features->xd__above_mbmi__overlappable_neighbors =
        xd->above_mbmi->overlappable_neighbors;
    features->xd__above_mbmi__interintra_mode =
        interintra_mode(xd->above_mbmi->interintra_mode);
    features->xd__above_mbmi__interintra_wedge_index =
        xd->above_mbmi->interintra_wedge_index;
    features->xd__above_mbmi__cfl_alpha_signs = xd->above_mbmi->cfl_alpha_signs;
    features->xd__above_mbmi__cfl_alpha_idx = xd->above_mbmi->cfl_alpha_idx;
    features->xd__above_mbmi__skip_txfm = xd->above_mbmi->skip_txfm;
    features->xd__above_mbmi__tx_size = xd->above_mbmi->tx_size;
    features->xd__above_mbmi__ref_mv_idx = xd->above_mbmi->ref_mv_idx;
    features->xd__above_mbmi__skip_mode = xd->above_mbmi->skip_mode;
    features->xd__above_mbmi__use_intrabc = xd->above_mbmi->use_intrabc;
    features->xd__above_mbmi__comp_group_idx = xd->above_mbmi->comp_group_idx;
    features->xd__above_mbmi__compound_idx = xd->above_mbmi->compound_idx;
    features->xd__above_mbmi__use_wedge_interintra =
        xd->above_mbmi->use_wedge_interintra;
    features->xd__above_mbmi__cdef_strength = xd->above_mbmi->cdef_strength;

    // xd->above_mbmi->interp_filter
    features->xd__above_mbmi__interp_filters__as_filters__y_filter =
        interp_filter(xd->above_mbmi->interp_filters.as_filters.y_filter);
    features->xd__above_mbmi__interp_filters__as_filters__x_filter =
        interp_filter(xd->above_mbmi->interp_filters.as_filters.x_filter);

    // xd->above_mbmi->mv
    features->xd__above_mbmi__mv__0__as_mv__row =
        xd->above_mbmi->mv[0].as_mv.row;
    features->xd__above_mbmi__mv__1__as_mv__col =
        xd->above_mbmi->mv[1].as_mv.col;
  }
  // // rd_stats
  // features->rd_stats__rate = rd_stats->rate;
  // features->rd_stats__zero_rate = rd_stats->zero_rate;
  // features->rd_stats__dist = rd_stats->dist;
  // features->rd_stats__rdcost = rd_stats->rdcost;
  // features->rd_stats__sse = rd_stats->sse;
  // features->rd_stats__skip_txfm = rd_stats->skip_txfm;
  //
  // // rd_stats_y
  // features->rd_stats_y__rate = rd_stats_y->rate;
  // features->rd_stats_y__zero_rate = rd_stats_y->zero_rate;
  // features->rd_stats_y__dist = rd_stats_y->dist;
  // features->rd_stats_y__rdcost = rd_stats_y->rdcost;
  // features->rd_stats_y__sse = rd_stats_y->sse;
  // features->rd_stats_y__skip_txfm = rd_stats_y->skip_txfm;
  //
  // // rd_stats_uv
  // features->rd_stats_uv__rate = rd_stats_uv->rate;
  // features->rd_stats_uv__zero_rate = rd_stats_uv->zero_rate;
  // features->rd_stats_uv__dist = rd_stats_uv->dist;
  // features->rd_stats_uv__rdcost = rd_stats_uv->rdcost;
  // features->rd_stats_uv__sse = rd_stats_uv->sse;
  // features->rd_stats_uv__skip_txfm = rd_stats_uv->skip_txfm;

  // cpi
  features->cpi__skip_tpl_setup_stats = cpi->skip_tpl_setup_stats;
  features->cpi__tpl_rdmult_scaling_factors = *cpi->tpl_rdmult_scaling_factors;
  features->cpi__rt_reduce_num_ref_buffers = cpi->rt_reduce_num_ref_buffers;
  features->cpi__framerate = cpi->framerate;
  features->cpi__ref_frame_flags = cpi->ref_frame_flags;
  features->cpi__speed = cpi->speed;
  features->cpi__all_one_sided_refs = cpi->all_one_sided_refs;
  features->cpi__gf_frame_index = cpi->gf_frame_index;
  features->cpi__droppable = cpi->droppable;
  features->cpi__data_alloc_width = cpi->data_alloc_width;
  features->cpi__data_alloc_height = cpi->data_alloc_height;
  features->cpi__initial_mbs = cpi->initial_mbs;
  features->cpi__frame_size_related_setup_done =
      cpi->frame_size_related_setup_done;
  features->cpi__last_coded_width = cpi->last_coded_width;
  features->cpi__last_coded_height = cpi->last_coded_height;
  features->cpi__num_frame_recode = cpi->num_frame_recode;
  features->cpi__intrabc_used = cpi->intrabc_used;
  features->cpi__prune_ref_frame_mask = cpi->prune_ref_frame_mask;
  features->cpi__use_screen_content_tools = cpi->use_screen_content_tools;
  features->cpi__is_screen_content_type = cpi->is_screen_content_type;
  features->cpi__frame_header_count = cpi->frame_header_count;
  features->cpi__deltaq_used = cpi->deltaq_used;
  features->cpi__last_frame_type = frame_type(cpi->last_frame_type);
  features->cpi__num_tg = cpi->num_tg;
  features->cpi__superres_mode = superres_mode(cpi->superres_mode);
  features->cpi__fp_block_size = block_size(cpi->fp_block_size);
  features->cpi__sb_counter = cpi->sb_counter;
  features->cpi__ref_refresh_index = cpi->ref_refresh_index;
  features->cpi__refresh_idx_available = cpi->refresh_idx_available;
  features->cpi__ref_idx_to_skip = cpi->ref_idx_to_skip;
  features->cpi__do_frame_data_update = cpi->do_frame_data_update;
  features->cpi__ext_rate_scale = cpi->ext_rate_scale;
  features->cpi__weber_bsize = block_size(cpi->weber_bsize);
  features->cpi__norm_wiener_variance = cpi->norm_wiener_variance;
  features->cpi__is_dropped_frame = cpi->is_dropped_frame;
  features->cpi__rec_sse = cpi->rec_sse;
  features->cpi__frames_since_last_update = cpi->frames_since_last_update;
  features->cpi__palette_pixel_num = cpi->palette_pixel_num;
  features->cpi__scaled_last_source_available =
      cpi->scaled_last_source_available;

  // cpi->ppi
  features->cpi__ppi__ts_start_last_show_frame =
      cpi->ppi->ts_start_last_show_frame;
  features->cpi__ppi__ts_end_last_show_frame = cpi->ppi->ts_end_last_show_frame;
  features->cpi__ppi__num_fp_contexts = cpi->ppi->num_fp_contexts;
  features->cpi__ppi__filter_level__0 = cpi->ppi->filter_level[0];
  features->cpi__ppi__filter_level__1 = cpi->ppi->filter_level[1];
  features->cpi__ppi__filter_level_u = cpi->ppi->filter_level_u;
  features->cpi__ppi__filter_level_v = cpi->ppi->filter_level_v;
  features->cpi__ppi__seq_params_locked = cpi->ppi->seq_params_locked;
  features->cpi__ppi__internal_altref_allowed =
      cpi->ppi->internal_altref_allowed;
  features->cpi__ppi__show_existing_alt_ref = cpi->ppi->show_existing_alt_ref;
  features->cpi__ppi__lap_enabled = cpi->ppi->lap_enabled;
  features->cpi__ppi__b_calculate_psnr = cpi->ppi->b_calculate_psnr;
  features->cpi__ppi__frames_left = cpi->ppi->frames_left;
  features->cpi__ppi__use_svc = cpi->ppi->use_svc;
  features->cpi__ppi__buffer_removal_time_present =
      cpi->ppi->buffer_removal_time_present;
  features->cpi__ppi__number_temporal_layers = cpi->ppi->number_temporal_layers;
  features->cpi__ppi__number_spatial_layers = cpi->ppi->number_spatial_layers;
  features->cpi__ppi__tpl_sb_rdmult_scaling_factors =
      *cpi->ppi->tpl_sb_rdmult_scaling_factors;

  // cpi->ppi->gf_group
  features->cpi__ppi__gf_group__max_layer_depth =
      cpi->ppi->gf_group.max_layer_depth;
  features->cpi__ppi__gf_group__max_layer_depth_allowed =
      cpi->ppi->gf_group.max_layer_depth_allowed;

  // cpi->ppi->gf_state
  features->cpi__ppi__gf_state__arf_gf_boost_lst =
      cpi->ppi->gf_state.arf_gf_boost_lst;

  // cpi->ppi->twopass
  features->cpi__ppi__twopass__section_intra_rating =
      cpi->ppi->twopass.section_intra_rating;
  features->cpi__ppi__twopass__first_pass_done =
      cpi->ppi->twopass.first_pass_done;
  features->cpi__ppi__twopass__bits_left = cpi->ppi->twopass.bits_left;
  features->cpi__ppi__twopass__modified_error_min =
      cpi->ppi->twopass.modified_error_min;
  features->cpi__ppi__twopass__modified_error_max =
      cpi->ppi->twopass.modified_error_max;
  features->cpi__ppi__twopass__modified_error_left =
      cpi->ppi->twopass.modified_error_left;
  features->cpi__ppi__twopass__kf_group_bits = cpi->ppi->twopass.kf_group_bits;
  features->cpi__ppi__twopass__kf_group_error_left =
      cpi->ppi->twopass.kf_group_error_left;
  features->cpi__ppi__twopass__bpm_factor = cpi->ppi->twopass.bpm_factor;
  features->cpi__ppi__twopass__rolling_arf_group_target_bits =
      cpi->ppi->twopass.rolling_arf_group_target_bits;
  features->cpi__ppi__twopass__rolling_arf_group_actual_bits =
      cpi->ppi->twopass.rolling_arf_group_actual_bits;
  features->cpi__ppi__twopass__sr_update_lag = cpi->ppi->twopass.sr_update_lag;
  features->cpi__ppi__twopass__kf_zeromotion_pct =
      cpi->ppi->twopass.kf_zeromotion_pct;
  features->cpi__ppi__twopass__last_kfgroup_zeromotion_pct =
      cpi->ppi->twopass.last_kfgroup_zeromotion_pct;
  features->cpi__ppi__twopass__extend_minq = cpi->ppi->twopass.extend_minq;
  features->cpi__ppi__twopass__extend_maxq = cpi->ppi->twopass.extend_maxq;

  // cpi->ppi->twopass->firstpass_info->total_stats
  features->cpi__ppi__twopass__firstpass_info__total_stats__frame =
      cpi->ppi->twopass.firstpass_info.total_stats.frame;
  features->cpi__ppi__twopass__firstpass_info__total_stats__weight =
      cpi->ppi->twopass.firstpass_info.total_stats.weight;
  features->cpi__ppi__twopass__firstpass_info__total_stats__intra_error =
      cpi->ppi->twopass.firstpass_info.total_stats.intra_error;
  features
      ->cpi__ppi__twopass__firstpass_info__total_stats__frame_avg_wavelet_energy =
      cpi->ppi->twopass.firstpass_info.total_stats.frame_avg_wavelet_energy;
  features->cpi__ppi__twopass__firstpass_info__total_stats__coded_error =
      cpi->ppi->twopass.firstpass_info.total_stats.coded_error;
  features->cpi__ppi__twopass__firstpass_info__total_stats__sr_coded_error =
      cpi->ppi->twopass.firstpass_info.total_stats.sr_coded_error;
  features->cpi__ppi__twopass__firstpass_info__total_stats__pcnt_inter =
      cpi->ppi->twopass.firstpass_info.total_stats.pcnt_inter;
  features->cpi__ppi__twopass__firstpass_info__total_stats__pcnt_motion =
      cpi->ppi->twopass.firstpass_info.total_stats.pcnt_motion;
  features->cpi__ppi__twopass__firstpass_info__total_stats__pcnt_second_ref =
      cpi->ppi->twopass.firstpass_info.total_stats.pcnt_second_ref;
  features->cpi__ppi__twopass__firstpass_info__total_stats__pcnt_neutral =
      cpi->ppi->twopass.firstpass_info.total_stats.pcnt_neutral;
  features->cpi__ppi__twopass__firstpass_info__total_stats__intra_skip_pct =
      cpi->ppi->twopass.firstpass_info.total_stats.intra_skip_pct;
  features->cpi__ppi__twopass__firstpass_info__total_stats__inactive_zone_rows =
      cpi->ppi->twopass.firstpass_info.total_stats.inactive_zone_rows;
  features->cpi__ppi__twopass__firstpass_info__total_stats__inactive_zone_cols =
      cpi->ppi->twopass.firstpass_info.total_stats.inactive_zone_cols;
  features->cpi__ppi__twopass__firstpass_info__total_stats__MVr =
      cpi->ppi->twopass.firstpass_info.total_stats.MVr;
  features->cpi__ppi__twopass__firstpass_info__total_stats__mvr_abs =
      cpi->ppi->twopass.firstpass_info.total_stats.mvr_abs;
  features->cpi__ppi__twopass__firstpass_info__total_stats__MVc =
      cpi->ppi->twopass.firstpass_info.total_stats.MVc;
  features->cpi__ppi__twopass__firstpass_info__total_stats__mvc_abs =
      cpi->ppi->twopass.firstpass_info.total_stats.mvc_abs;
  features->cpi__ppi__twopass__firstpass_info__total_stats__MVrv =
      cpi->ppi->twopass.firstpass_info.total_stats.MVrv;
  features->cpi__ppi__twopass__firstpass_info__total_stats__MVcv =
      cpi->ppi->twopass.firstpass_info.total_stats.MVcv;
  features->cpi__ppi__twopass__firstpass_info__total_stats__mv_in_out_count =
      cpi->ppi->twopass.firstpass_info.total_stats.mv_in_out_count;
  features->cpi__ppi__twopass__firstpass_info__total_stats__new_mv_count =
      cpi->ppi->twopass.firstpass_info.total_stats.new_mv_count;
  features->cpi__ppi__twopass__firstpass_info__total_stats__duration =
      cpi->ppi->twopass.firstpass_info.total_stats.duration;
  features->cpi__ppi__twopass__firstpass_info__total_stats__count =
      cpi->ppi->twopass.firstpass_info.total_stats.count;
  features->cpi__ppi__twopass__firstpass_info__total_stats__raw_error_stdev =
      cpi->ppi->twopass.firstpass_info.total_stats.raw_error_stdev;
  features->cpi__ppi__twopass__firstpass_info__total_stats__is_flash =
      cpi->ppi->twopass.firstpass_info.total_stats.is_flash;
  features->cpi__ppi__twopass__firstpass_info__total_stats__noise_var =
      cpi->ppi->twopass.firstpass_info.total_stats.noise_var;
  features->cpi__ppi__twopass__firstpass_info__total_stats__cor_coeff =
      cpi->ppi->twopass.firstpass_info.total_stats.cor_coeff;
  features->cpi__ppi__twopass__firstpass_info__total_stats__log_intra_error =
      cpi->ppi->twopass.firstpass_info.total_stats.log_intra_error;
  features->cpi__ppi__twopass__firstpass_info__total_stats__log_coded_error =
      cpi->ppi->twopass.firstpass_info.total_stats.log_coded_error;

  // cpi->ppi->p_rc
  features->cpi__ppi__p_rc__gf_group_bits = cpi->ppi->p_rc.gf_group_bits;
  features->cpi__ppi__p_rc__kf_boost = cpi->ppi->p_rc.kf_boost;
  features->cpi__ppi__p_rc__gfu_boost = cpi->ppi->p_rc.gfu_boost;
  features->cpi__ppi__p_rc__cur_gf_index = cpi->ppi->p_rc.cur_gf_index;
  features->cpi__ppi__p_rc__num_regions = cpi->ppi->p_rc.num_regions;
  features->cpi__ppi__p_rc__regions_offset = cpi->ppi->p_rc.regions_offset;
  features->cpi__ppi__p_rc__frames_till_regions_update =
      cpi->ppi->p_rc.frames_till_regions_update;
  features->cpi__ppi__p_rc__baseline_gf_interval =
      cpi->ppi->p_rc.baseline_gf_interval;
  features->cpi__ppi__p_rc__constrained_gf_group =
      cpi->ppi->p_rc.constrained_gf_group;
  features->cpi__ppi__p_rc__this_key_frame_forced =
      cpi->ppi->p_rc.this_key_frame_forced;
  features->cpi__ppi__p_rc__next_key_frame_forced =
      cpi->ppi->p_rc.next_key_frame_forced;
  features->cpi__ppi__p_rc__starting_buffer_level =
      cpi->ppi->p_rc.starting_buffer_level;
  features->cpi__ppi__p_rc__optimal_buffer_level =
      cpi->ppi->p_rc.optimal_buffer_level;
  features->cpi__ppi__p_rc__maximum_buffer_size =
      cpi->ppi->p_rc.maximum_buffer_size;
  features->cpi__ppi__p_rc__arf_q = cpi->ppi->p_rc.arf_q;
  features->cpi__ppi__p_rc__arf_boost_factor = cpi->ppi->p_rc.arf_boost_factor;
  features->cpi__ppi__p_rc__base_layer_qp = cpi->ppi->p_rc.base_layer_qp;
  features->cpi__ppi__p_rc__num_stats_used_for_kf_boost =
      cpi->ppi->p_rc.num_stats_used_for_kf_boost;
  features->cpi__ppi__p_rc__num_stats_used_for_gfu_boost =
      cpi->ppi->p_rc.num_stats_used_for_gfu_boost;
  features->cpi__ppi__p_rc__num_stats_required_for_gfu_boost =
      cpi->ppi->p_rc.num_stats_required_for_gfu_boost;
  features->cpi__ppi__p_rc__enable_scenecut_detection =
      cpi->ppi->p_rc.enable_scenecut_detection;
  features->cpi__ppi__p_rc__use_arf_in_this_kf_group =
      cpi->ppi->p_rc.use_arf_in_this_kf_group;
  features->cpi__ppi__p_rc__ni_frames = cpi->ppi->p_rc.ni_frames;
  features->cpi__ppi__p_rc__tot_q = cpi->ppi->p_rc.tot_q;
  features->cpi__ppi__p_rc__last_kf_qindex = cpi->ppi->p_rc.last_kf_qindex;
  features->cpi__ppi__p_rc__last_boosted_qindex =
      cpi->ppi->p_rc.last_boosted_qindex;
  features->cpi__ppi__p_rc__avg_q = cpi->ppi->p_rc.avg_q;
  features->cpi__ppi__p_rc__total_actual_bits =
      cpi->ppi->p_rc.total_actual_bits;
  features->cpi__ppi__p_rc__total_target_bits =
      cpi->ppi->p_rc.total_target_bits;
  features->cpi__ppi__p_rc__buffer_level = cpi->ppi->p_rc.buffer_level;
  features->cpi__ppi__p_rc__rate_error_estimate =
      cpi->ppi->p_rc.rate_error_estimate;
  features->cpi__ppi__p_rc__vbr_bits_off_target =
      cpi->ppi->p_rc.vbr_bits_off_target;
  features->cpi__ppi__p_rc__vbr_bits_off_target_fast =
      cpi->ppi->p_rc.vbr_bits_off_target_fast;
  features->cpi__ppi__p_rc__bits_off_target = cpi->ppi->p_rc.bits_off_target;
  features->cpi__ppi__p_rc__rolling_target_bits =
      cpi->ppi->p_rc.rolling_target_bits;
  features->cpi__ppi__p_rc__rolling_actual_bits =
      cpi->ppi->p_rc.rolling_actual_bits;

  // cpi->ppi->tf_info
  features->cpi__ppi__tf_info__is_temporal_filter_on =
      cpi->ppi->tf_info.is_temporal_filter_on;
  features->cpi__ppi__tf_info__frame_diff__0__sum =
      cpi->ppi->tf_info.frame_diff[0].sum;
  features->cpi__ppi__tf_info__frame_diff__0__sse =
      cpi->ppi->tf_info.frame_diff[0].sse;
  features->cpi__ppi__tf_info__frame_diff__1__sum =
      cpi->ppi->tf_info.frame_diff[1].sum;
  features->cpi__ppi__tf_info__frame_diff__1__sse =
      cpi->ppi->tf_info.frame_diff[1].sse;
  features->cpi__ppi__tf_info__tf_buf_gf_index__0 =
      cpi->ppi->tf_info.tf_buf_gf_index[0];
  features->cpi__ppi__tf_info__tf_buf_gf_index__1 =
      cpi->ppi->tf_info.tf_buf_gf_index[1];
  features->cpi__ppi__tf_info__tf_buf_display_index_offset__0 =
      cpi->ppi->tf_info.tf_buf_display_index_offset[0];
  features->cpi__ppi__tf_info__tf_buf_display_index_offset__1 =
      cpi->ppi->tf_info.tf_buf_display_index_offset[1];
  features->cpi__ppi__tf_info__tf_buf_valid__0 =
      cpi->ppi->tf_info.tf_buf_valid[0];
  features->cpi__ppi__tf_info__tf_buf_valid__1 =
      cpi->ppi->tf_info.tf_buf_valid[1];

  // cpi->ppi->seq_params
  features->cpi__ppi__seq_params__num_bits_width =
      cpi->ppi->seq_params.num_bits_width;
  features->cpi__ppi__seq_params__num_bits_height =
      cpi->ppi->seq_params.num_bits_height;
  features->cpi__ppi__seq_params__max_frame_width =
      cpi->ppi->seq_params.max_frame_width;
  features->cpi__ppi__seq_params__max_frame_height =
      cpi->ppi->seq_params.max_frame_height;
  features->cpi__ppi__seq_params__frame_id_numbers_present_flag =
      cpi->ppi->seq_params.frame_id_numbers_present_flag;
  features->cpi__ppi__seq_params__frame_id_length =
      cpi->ppi->seq_params.frame_id_length;
  features->cpi__ppi__seq_params__delta_frame_id_length =
      cpi->ppi->seq_params.delta_frame_id_length;
  features->cpi__ppi__seq_params__sb_size =
      block_size(cpi->ppi->seq_params.sb_size);
  features->cpi__ppi__seq_params__mib_size = cpi->ppi->seq_params.mib_size;
  features->cpi__ppi__seq_params__mib_size_log2 =
      cpi->ppi->seq_params.mib_size_log2;
  features->cpi__ppi__seq_params__force_screen_content_tools =
      screen_content_tool(cpi->ppi->seq_params.force_screen_content_tools);
  features->cpi__ppi__seq_params__still_picture =
      cpi->ppi->seq_params.still_picture;
  features->cpi__ppi__seq_params__reduced_still_picture_hdr =
      cpi->ppi->seq_params.reduced_still_picture_hdr;
  features->cpi__ppi__seq_params__force_integer_mv =
      force_integer_mv(cpi->ppi->seq_params.force_integer_mv);
  features->cpi__ppi__seq_params__enable_filter_intra =
      cpi->ppi->seq_params.enable_filter_intra;
  features->cpi__ppi__seq_params__enable_intra_edge_filter =
      cpi->ppi->seq_params.enable_intra_edge_filter;
  features->cpi__ppi__seq_params__enable_interintra_compound =
      cpi->ppi->seq_params.enable_interintra_compound;
  features->cpi__ppi__seq_params__enable_masked_compound =
      cpi->ppi->seq_params.enable_masked_compound;
  features->cpi__ppi__seq_params__enable_dual_filter =
      cpi->ppi->seq_params.enable_dual_filter;
  features->cpi__ppi__seq_params__enable_warped_motion =
      cpi->ppi->seq_params.enable_warped_motion;
  features->cpi__ppi__seq_params__enable_superres =
      cpi->ppi->seq_params.enable_superres;
  features->cpi__ppi__seq_params__enable_cdef =
      cpi->ppi->seq_params.enable_cdef;
  features->cpi__ppi__seq_params__enable_restoration =
      cpi->ppi->seq_params.enable_restoration;
  features->cpi__ppi__seq_params__profile =
      bitstream_profile(cpi->ppi->seq_params.profile);
  features->cpi__ppi__seq_params__bit_depth = cpi->ppi->seq_params.bit_depth;
  features->cpi__ppi__seq_params__use_highbitdepth =
      cpi->ppi->seq_params.use_highbitdepth;
  features->cpi__ppi__seq_params__monochrome = cpi->ppi->seq_params.monochrome;
  features->cpi__ppi__seq_params__color_primaries =
      color_primary(cpi->ppi->seq_params.color_primaries);
  features->cpi__ppi__seq_params__transfer_characteristics =
      transfer_characteristic(cpi->ppi->seq_params.transfer_characteristics);
  features->cpi__ppi__seq_params__matrix_coefficients =
      matrix_coefficient(cpi->ppi->seq_params.matrix_coefficients);
  features->cpi__ppi__seq_params__color_range =
      cpi->ppi->seq_params.color_range;
  features->cpi__ppi__seq_params__subsampling_x =
      cpi->ppi->seq_params.subsampling_x;
  features->cpi__ppi__seq_params__subsampling_y =
      cpi->ppi->seq_params.subsampling_y;
  features->cpi__ppi__seq_params__chroma_sample_position =
      chroma_sample_position(cpi->ppi->seq_params.chroma_sample_position);
  features->cpi__ppi__seq_params__separate_uv_delta_q =
      cpi->ppi->seq_params.separate_uv_delta_q;
  features->cpi__ppi__seq_params__film_grain_params_present =
      cpi->ppi->seq_params.film_grain_params_present;
  features->cpi__ppi__seq_params__operating_points_cnt_minus_1 =
      cpi->ppi->seq_params.operating_points_cnt_minus_1;
  features->cpi__ppi__seq_params__has_nonzero_operating_point_idc =
      cpi->ppi->seq_params.has_nonzero_operating_point_idc;

  // cpi->ppi->tpl_data
  features->cpi__ppi__tpl_data__ready = cpi->ppi->tpl_data.ready;
  features->cpi__ppi__tpl_data__tpl_stats_block_mis_log2 =
      cpi->ppi->tpl_data.tpl_stats_block_mis_log2;
  features->cpi__ppi__tpl_data__tpl_bsize_1d = cpi->ppi->tpl_data.tpl_bsize_1d;
  features->cpi__ppi__tpl_data__frame_idx = cpi->ppi->tpl_data.frame_idx;
  features->cpi__ppi__tpl_data__border_in_pixels =
      cpi->ppi->tpl_data.border_in_pixels;
  features->cpi__ppi__tpl_data__r0_adjust_factor =
      cpi->ppi->tpl_data.r0_adjust_factor;

  // cpi->ppi->tpl_data->tpl_frame
  features->cpi__ppi__tpl_data__tpl_frame__is_valid =
      cpi->ppi->tpl_data.tpl_frame->is_valid;
  features->cpi__ppi__tpl_data__tpl_frame__stride =
      cpi->ppi->tpl_data.tpl_frame->stride;
  features->cpi__ppi__tpl_data__tpl_frame__width =
      cpi->ppi->tpl_data.tpl_frame->width;
  features->cpi__ppi__tpl_data__tpl_frame__height =
      cpi->ppi->tpl_data.tpl_frame->height;
  features->cpi__ppi__tpl_data__tpl_frame__mi_rows =
      cpi->ppi->tpl_data.tpl_frame->mi_rows;
  features->cpi__ppi__tpl_data__tpl_frame__mi_cols =
      cpi->ppi->tpl_data.tpl_frame->mi_cols;
  features->cpi__ppi__tpl_data__tpl_frame__base_rdmult =
      cpi->ppi->tpl_data.tpl_frame->base_rdmult;
  features->cpi__ppi__tpl_data__tpl_frame__frame_display_index =
      cpi->ppi->tpl_data.tpl_frame->frame_display_index;
  features->cpi__ppi__tpl_data__tpl_frame__use_pred_sad =
      cpi->ppi->tpl_data.tpl_frame->use_pred_sad;

  // cpi->ppi->tpl_data->tpl_frame->tpl_stats_ptr
  features->cpi__ppi__tpl_data__tpl_frame__tpl_stats_ptr__srcrf_sse =
      cpi->ppi->tpl_data.tpl_frame->tpl_stats_ptr->srcrf_sse;
  features->cpi__ppi__tpl_data__tpl_frame__tpl_stats_ptr__srcrf_dist =
      cpi->ppi->tpl_data.tpl_frame->tpl_stats_ptr->srcrf_dist;
  features->cpi__ppi__tpl_data__tpl_frame__tpl_stats_ptr__recrf_sse =
      cpi->ppi->tpl_data.tpl_frame->tpl_stats_ptr->recrf_sse;
  features->cpi__ppi__tpl_data__tpl_frame__tpl_stats_ptr__recrf_dist =
      cpi->ppi->tpl_data.tpl_frame->tpl_stats_ptr->recrf_dist;
  features->cpi__ppi__tpl_data__tpl_frame__tpl_stats_ptr__intra_sse =
      cpi->ppi->tpl_data.tpl_frame->tpl_stats_ptr->intra_sse;
  features->cpi__ppi__tpl_data__tpl_frame__tpl_stats_ptr__intra_dist =
      cpi->ppi->tpl_data.tpl_frame->tpl_stats_ptr->intra_dist;
  features->cpi__ppi__tpl_data__tpl_frame__tpl_stats_ptr__mc_dep_rate =
      cpi->ppi->tpl_data.tpl_frame->tpl_stats_ptr->mc_dep_rate;
  features->cpi__ppi__tpl_data__tpl_frame__tpl_stats_ptr__mc_dep_dist =
      cpi->ppi->tpl_data.tpl_frame->tpl_stats_ptr->mc_dep_dist;
  features->cpi__ppi__tpl_data__tpl_frame__tpl_stats_ptr__intra_cost =
      cpi->ppi->tpl_data.tpl_frame->tpl_stats_ptr->intra_cost;
  features->cpi__ppi__tpl_data__tpl_frame__tpl_stats_ptr__inter_cost =
      cpi->ppi->tpl_data.tpl_frame->tpl_stats_ptr->inter_cost;
  features->cpi__ppi__tpl_data__tpl_frame__tpl_stats_ptr__srcrf_rate =
      cpi->ppi->tpl_data.tpl_frame->tpl_stats_ptr->srcrf_rate;
  features->cpi__ppi__tpl_data__tpl_frame__tpl_stats_ptr__recrf_rate =
      cpi->ppi->tpl_data.tpl_frame->tpl_stats_ptr->recrf_rate;
  features->cpi__ppi__tpl_data__tpl_frame__tpl_stats_ptr__intra_rate =
      cpi->ppi->tpl_data.tpl_frame->tpl_stats_ptr->intra_rate;

  // cpi->ppi->tpl_data->sf
  features->cpi__ppi__tpl_data__sf__x_scale_fp =
      cpi->ppi->tpl_data.sf.x_scale_fp;
  features->cpi__ppi__tpl_data__sf__y_scale_fp =
      cpi->ppi->tpl_data.sf.y_scale_fp;
  features->cpi__ppi__tpl_data__sf__x_step_q4 = cpi->ppi->tpl_data.sf.x_step_q4;
  features->cpi__ppi__tpl_data__sf__y_step_q4 = cpi->ppi->tpl_data.sf.y_step_q4;

  // cpi->common
  features->cpi__common__width = cpi->common.width;
  features->cpi__common__height = cpi->common.height;
  features->cpi__common__render_width = cpi->common.render_width;
  features->cpi__common__render_height = cpi->common.render_height;
  features->cpi__common__superres_upscaled_width =
      cpi->common.superres_upscaled_width;
  features->cpi__common__superres_upscaled_height =
      cpi->common.superres_upscaled_height;
  features->cpi__common__superres_scale_denominator =
      cpi->common.superres_scale_denominator;
  features->cpi__common__frame_presentation_time =
      cpi->common.frame_presentation_time;
  features->cpi__common__show_frame = cpi->common.show_frame;
  features->cpi__common__showable_frame = cpi->common.showable_frame;
  features->cpi__common__show_existing_frame = cpi->common.show_existing_frame;

  // cpi->common->current_frame
  features->cpi__common__current_frame__frame_type =
      frame_type(cpi->common.current_frame.frame_type);
  features->cpi__common__current_frame__reference_mode =
      reference_mode(cpi->common.current_frame.reference_mode);
  features->cpi__common__current_frame__order_hint =
      cpi->common.current_frame.order_hint;
  features->cpi__common__current_frame__display_order_hint =
      cpi->common.current_frame.display_order_hint;
  features->cpi__common__current_frame__pyramid_level =
      cpi->common.current_frame.pyramid_level;
  features->cpi__common__current_frame__frame_number =
      cpi->common.current_frame.frame_number;
  features->cpi__common__current_frame__refresh_frame_flags =
      cpi->common.current_frame.refresh_frame_flags;
  features->cpi__common__current_frame__frame_refs_short_signaling =
      cpi->common.current_frame.frame_refs_short_signaling;

  // cpi->common->sf_identity
  features->cpi__common__sf_identity__x_scale_fp =
      cpi->common.sf_identity.x_scale_fp;
  features->cpi__common__sf_identity__y_scale_fp =
      cpi->common.sf_identity.y_scale_fp;
  features->cpi__common__sf_identity__x_step_q4 =
      cpi->common.sf_identity.x_step_q4;
  features->cpi__common__sf_identity__y_step_q4 =
      cpi->common.sf_identity.y_step_q4;

  // cpi->common->features
  features->cpi__common__features__disable_cdf_update =
      cpi->common.features.disable_cdf_update;
  features->cpi__common__features__allow_high_precision_mv =
      cpi->common.features.allow_high_precision_mv;
  features->cpi__common__features__cur_frame_force_integer_mv =
      cpi->common.features.cur_frame_force_integer_mv;
  features->cpi__common__features__allow_screen_content_tools =
      cpi->common.features.allow_screen_content_tools;
  features->cpi__common__features__allow_intrabc =
      cpi->common.features.allow_intrabc;
  features->cpi__common__features__allow_warped_motion =
      cpi->common.features.allow_warped_motion;
  features->cpi__common__features__allow_ref_frame_mvs =
      cpi->common.features.allow_ref_frame_mvs;
  features->cpi__common__features__coded_lossless =
      cpi->common.features.coded_lossless;
  features->cpi__common__features__all_lossless =
      cpi->common.features.all_lossless;
  features->cpi__common__features__reduced_tx_set_used =
      cpi->common.features.reduced_tx_set_used;
  features->cpi__common__features__error_resilient_mode =
      cpi->common.features.error_resilient_mode;
  features->cpi__common__features__switchable_motion_mode =
      cpi->common.features.switchable_motion_mode;
  features->cpi__common__features__tx_mode =
      tx_mode(cpi->common.features.tx_mode);
  features->cpi__common__features__interp_filter =
      interp_filter(cpi->common.features.interp_filter);
  features->cpi__common__features__primary_ref_frame =
      cpi->common.features.primary_ref_frame;
  features->cpi__common__features__byte_alignment =
      cpi->common.features.byte_alignment;
  features->cpi__common__features__refresh_frame_context =
      refresh_frame_context_mode(cpi->common.features.refresh_frame_context);

  // cpi->common->mi_params
  features->cpi__common__mi_params__mb_rows = cpi->common.mi_params.mb_rows;
  features->cpi__common__mi_params__mb_cols = cpi->common.mi_params.mb_cols;
  features->cpi__common__mi_params__MBs = cpi->common.mi_params.MBs;
  features->cpi__common__mi_params__mi_rows = cpi->common.mi_params.mi_rows;
  features->cpi__common__mi_params__mi_cols = cpi->common.mi_params.mi_cols;
  features->cpi__common__mi_params__mi_stride = cpi->common.mi_params.mi_stride;

  // cpi->oxcf
  features->cpi__oxcf__noise_level = cpi->oxcf.noise_level;
  features->cpi__oxcf__noise_block_size = cpi->oxcf.noise_block_size;
  features->cpi__oxcf__enable_dnl_denoising = cpi->oxcf.enable_dnl_denoising;
  features->cpi__oxcf__tier_mask = cpi->oxcf.tier_mask;
  features->cpi__oxcf__border_in_pixels = cpi->oxcf.border_in_pixels;
  features->cpi__oxcf__max_threads = cpi->oxcf.max_threads;
  features->cpi__oxcf__speed = cpi->oxcf.speed;
  features->cpi__oxcf__profile = bitstream_profile(cpi->oxcf.profile);
  features->cpi__oxcf__pass = enc_pass(cpi->oxcf.pass);
  features->cpi__oxcf__passes = cpi->oxcf.passes;
  features->cpi__oxcf__mode = mode(cpi->oxcf.mode);
  features->cpi__oxcf__use_highbitdepth = cpi->oxcf.use_highbitdepth;
  features->cpi__oxcf__save_as_annexb = cpi->oxcf.save_as_annexb;

  // cpi->oxcf->input_cfg
  features->cpi__oxcf__input_cfg__init_framerate =
      cpi->oxcf.input_cfg.init_framerate;
  features->cpi__oxcf__input_cfg__input_bit_depth =
      cpi->oxcf.input_cfg.input_bit_depth;
  features->cpi__oxcf__input_cfg__limit = cpi->oxcf.input_cfg.limit;
  features->cpi__oxcf__input_cfg__chroma_subsampling_x =
      cpi->oxcf.input_cfg.chroma_subsampling_x;
  features->cpi__oxcf__input_cfg__chroma_subsampling_y =
      cpi->oxcf.input_cfg.chroma_subsampling_y;

  // cpi->oxcf->algo_cfg
  features->cpi__oxcf__algo_cfg__sharpness = cpi->oxcf.algo_cfg.sharpness;
  features->cpi__oxcf__algo_cfg__disable_trellis_quant =
      disable_trellis_quant(cpi->oxcf.algo_cfg.disable_trellis_quant);
  features->cpi__oxcf__algo_cfg__arnr_max_frames =
      cpi->oxcf.algo_cfg.arnr_max_frames;
  features->cpi__oxcf__algo_cfg__arnr_strength =
      cpi->oxcf.algo_cfg.arnr_strength;
  features->cpi__oxcf__algo_cfg__cdf_update_mode =
      cdf_update_mode(cpi->oxcf.algo_cfg.cdf_update_mode);
  features->cpi__oxcf__algo_cfg__enable_tpl_model =
      cpi->oxcf.algo_cfg.enable_tpl_model;
  features->cpi__oxcf__algo_cfg__enable_overlay =
      cpi->oxcf.algo_cfg.enable_overlay;
  features->cpi__oxcf__algo_cfg__loopfilter_control =
      loopfilter_control(cpi->oxcf.algo_cfg.loopfilter_control);
  features->cpi__oxcf__algo_cfg__skip_postproc_filtering =
      cpi->oxcf.algo_cfg.skip_postproc_filtering;

  // cpi->oxcf->rc_cfg
  features->cpi__oxcf__rc_cfg__starting_buffer_level_ms =
      cpi->oxcf.rc_cfg.starting_buffer_level_ms;
  features->cpi__oxcf__rc_cfg__optimal_buffer_level_ms =
      cpi->oxcf.rc_cfg.optimal_buffer_level_ms;
  features->cpi__oxcf__rc_cfg__maximum_buffer_size_ms =
      cpi->oxcf.rc_cfg.maximum_buffer_size_ms;
  features->cpi__oxcf__rc_cfg__target_bandwidth =
      cpi->oxcf.rc_cfg.target_bandwidth;
  features->cpi__oxcf__rc_cfg__vbr_corpus_complexity_lap =
      cpi->oxcf.rc_cfg.vbr_corpus_complexity_lap;
  features->cpi__oxcf__rc_cfg__max_intra_bitrate_pct =
      cpi->oxcf.rc_cfg.max_intra_bitrate_pct;
  features->cpi__oxcf__rc_cfg__max_inter_bitrate_pct =
      cpi->oxcf.rc_cfg.max_inter_bitrate_pct;
  features->cpi__oxcf__rc_cfg__gf_cbr_boost_pct =
      cpi->oxcf.rc_cfg.gf_cbr_boost_pct;
  features->cpi__oxcf__rc_cfg__min_cr = cpi->oxcf.rc_cfg.min_cr;
  features->cpi__oxcf__rc_cfg__drop_frames_water_mark =
      cpi->oxcf.rc_cfg.drop_frames_water_mark;
  features->cpi__oxcf__rc_cfg__under_shoot_pct =
      cpi->oxcf.rc_cfg.under_shoot_pct;
  features->cpi__oxcf__rc_cfg__over_shoot_pct = cpi->oxcf.rc_cfg.over_shoot_pct;
  features->cpi__oxcf__rc_cfg__worst_allowed_q =
      cpi->oxcf.rc_cfg.worst_allowed_q;
  features->cpi__oxcf__rc_cfg__best_allowed_q = cpi->oxcf.rc_cfg.best_allowed_q;
  features->cpi__oxcf__rc_cfg__cq_level = cpi->oxcf.rc_cfg.cq_level;
  features->cpi__oxcf__rc_cfg__mode = rc_mode(cpi->oxcf.rc_cfg.mode);
  features->cpi__oxcf__rc_cfg__vbrbias = cpi->oxcf.rc_cfg.vbrbias;
  features->cpi__oxcf__rc_cfg__vbrmin_section = cpi->oxcf.rc_cfg.vbrmin_section;
  features->cpi__oxcf__rc_cfg__vbrmax_section = cpi->oxcf.rc_cfg.vbrmax_section;

  // cpi->oxcf->q_cfg
  features->cpi__oxcf__q_cfg__use_fixed_qp_offsets =
      cpi->oxcf.q_cfg.use_fixed_qp_offsets;
  features->cpi__oxcf__q_cfg__qm_minlevel = cpi->oxcf.q_cfg.qm_minlevel;
  features->cpi__oxcf__q_cfg__qm_maxlevel = cpi->oxcf.q_cfg.qm_maxlevel;
  features->cpi__oxcf__q_cfg__quant_b_adapt = cpi->oxcf.q_cfg.quant_b_adapt;
  features->cpi__oxcf__q_cfg__aq_mode = aq_mode(cpi->oxcf.q_cfg.aq_mode);
  features->cpi__oxcf__q_cfg__deltaq_mode =
      deltaq_mode(cpi->oxcf.q_cfg.deltaq_mode);
  features->cpi__oxcf__q_cfg__deltaq_strength = cpi->oxcf.q_cfg.deltaq_strength;
  features->cpi__oxcf__q_cfg__enable_chroma_deltaq =
      cpi->oxcf.q_cfg.enable_chroma_deltaq;
  features->cpi__oxcf__q_cfg__enable_hdr_deltaq =
      cpi->oxcf.q_cfg.enable_hdr_deltaq;
  features->cpi__oxcf__q_cfg__using_qm = cpi->oxcf.q_cfg.using_qm;

  // cpi->tf_ctx
  features->cpi__tf_ctx__num_frames = cpi->tf_ctx.num_frames;
  features->cpi__tf_ctx__noise_levels__0 = cpi->tf_ctx.noise_levels[0];
  features->cpi__tf_ctx__noise_levels__1 = cpi->tf_ctx.noise_levels[1];
  features->cpi__tf_ctx__noise_levels__2 = cpi->tf_ctx.noise_levels[2];
  features->cpi__tf_ctx__num_pels = cpi->tf_ctx.num_pels;
  features->cpi__tf_ctx__mb_rows = cpi->tf_ctx.mb_rows;
  features->cpi__tf_ctx__mb_cols = cpi->tf_ctx.mb_cols;
  features->cpi__tf_ctx__q_factor = cpi->tf_ctx.q_factor;

  // cpi->rd
  features->cpi__rd__rdmult = cpi->rd.RDMULT;
  features->cpi__rd__r0 = cpi->rd.r0;

  // cpi->mv_search_params
  features->cpi__mv_search_params__max_mv_magnitude =
      cpi->mv_search_params.max_mv_magnitude;
  features->cpi__mv_search_params__mv_step_param =
      cpi->mv_search_params.mv_step_param;

  // cpi->frame_info
  features->cpi__frame_info__frame_width = cpi->frame_info.frame_width;
  features->cpi__frame_info__frame_height = cpi->frame_info.frame_height;
  features->cpi__frame_info__mi_rows = cpi->frame_info.mi_rows;
  features->cpi__frame_info__mi_cols = cpi->frame_info.mi_cols;
  features->cpi__frame_info__mb_rows = cpi->frame_info.mb_rows;
  features->cpi__frame_info__mb_cols = cpi->frame_info.mb_cols;
  features->cpi__frame_info__num_mbs = cpi->frame_info.num_mbs;
  features->cpi__frame_info__bit_depth = cpi->frame_info.bit_depth;
  features->cpi__frame_info__subsampling_x = cpi->frame_info.subsampling_x;
  features->cpi__frame_info__subsampling_y = cpi->frame_info.subsampling_y;

  // cpi->interp_search_flags
  features->cpi__interp_search_flags__default_interp_skip_flags =
      cpi->interp_search_flags.default_interp_skip_flags;
  features->cpi__interp_search_flags__interp_filter_search_mask =
      cpi->interp_search_flags.interp_filter_search_mask;

  // cpi->twopass_frame
  features->cpi__twopass_frame__mb_av_energy = cpi->twopass_frame.mb_av_energy;
  features->cpi__twopass_frame__fr_content_type =
      frame_content_type(cpi->twopass_frame.fr_content_type);
  features->cpi__twopass_frame__frame_avg_haar_energy =
      cpi->twopass_frame.frame_avg_haar_energy;

  // cpi->twopass_frame->stats_in
  features->cpi__twopass_frame__stats_in__frame =
      cpi->twopass_frame.stats_in->frame;
  features->cpi__twopass_frame__stats_in__weight =
      cpi->twopass_frame.stats_in->weight;
  features->cpi__twopass_frame__stats_in__intra_error =
      cpi->twopass_frame.stats_in->intra_error;
  features->cpi__twopass_frame__stats_in__frame_avg_wavelet_energy =
      cpi->twopass_frame.stats_in->frame_avg_wavelet_energy;
  features->cpi__twopass_frame__stats_in__coded_error =
      cpi->twopass_frame.stats_in->coded_error;
  features->cpi__twopass_frame__stats_in__sr_coded_error =
      cpi->twopass_frame.stats_in->sr_coded_error;
  features->cpi__twopass_frame__stats_in__pcnt_inter =
      cpi->twopass_frame.stats_in->pcnt_inter;
  features->cpi__twopass_frame__stats_in__pcnt_motion =
      cpi->twopass_frame.stats_in->pcnt_motion;
  features->cpi__twopass_frame__stats_in__pcnt_second_ref =
      cpi->twopass_frame.stats_in->pcnt_second_ref;
  features->cpi__twopass_frame__stats_in__pcnt_neutral =
      cpi->twopass_frame.stats_in->pcnt_neutral;
  features->cpi__twopass_frame__stats_in__intra_skip_pct =
      cpi->twopass_frame.stats_in->intra_skip_pct;
  features->cpi__twopass_frame__stats_in__inactive_zone_rows =
      cpi->twopass_frame.stats_in->inactive_zone_rows;
  features->cpi__twopass_frame__stats_in__inactive_zone_cols =
      cpi->twopass_frame.stats_in->inactive_zone_cols;
  features->cpi__twopass_frame__stats_in__MVr =
      cpi->twopass_frame.stats_in->MVr;
  features->cpi__twopass_frame__stats_in__mvr_abs =
      cpi->twopass_frame.stats_in->mvr_abs;
  features->cpi__twopass_frame__stats_in__MVc =
      cpi->twopass_frame.stats_in->MVc;
  features->cpi__twopass_frame__stats_in__mvc_abs =
      cpi->twopass_frame.stats_in->mvc_abs;
  features->cpi__twopass_frame__stats_in__MVrv =
      cpi->twopass_frame.stats_in->MVrv;
  features->cpi__twopass_frame__stats_in__MVcv =
      cpi->twopass_frame.stats_in->MVcv;
  features->cpi__twopass_frame__stats_in__mv_in_out_count =
      cpi->twopass_frame.stats_in->mv_in_out_count;
  features->cpi__twopass_frame__stats_in__new_mv_count =
      cpi->twopass_frame.stats_in->new_mv_count;
  features->cpi__twopass_frame__stats_in__duration =
      cpi->twopass_frame.stats_in->duration;
  features->cpi__twopass_frame__stats_in__count =
      cpi->twopass_frame.stats_in->count;
  features->cpi__twopass_frame__stats_in__raw_error_stdev =
      cpi->twopass_frame.stats_in->raw_error_stdev;
  features->cpi__twopass_frame__stats_in__is_flash =
      cpi->twopass_frame.stats_in->is_flash;
  features->cpi__twopass_frame__stats_in__noise_var =
      cpi->twopass_frame.stats_in->noise_var;
  features->cpi__twopass_frame__stats_in__cor_coeff =
      cpi->twopass_frame.stats_in->cor_coeff;
  features->cpi__twopass_frame__stats_in__log_intra_error =
      cpi->twopass_frame.stats_in->log_intra_error;
  features->cpi__twopass_frame__stats_in__log_coded_error =
      cpi->twopass_frame.stats_in->log_coded_error;

  // // tile_data
  // features->tile_data__abs_sum_level = tile_data->abs_sum_level;
  // features->tile_data__allow_update_cdf = tile_data->allow_update_cdf;
  //
  // // tile_data->tile_info
  //
  // features->tile_data__tile_info__mi_row_start =
  //     tile_data->tile_info.mi_row_start;
  // features->tile_data__tile_info__mi_row_end = tile_data->tile_info.mi_row_end;
  // features->tile_data__tile_info__mi_col_start =
  //     tile_data->tile_info.mi_col_start;
  // features->tile_data__tile_info__mi_col_end = tile_data->tile_info.mi_col_end;
  // features->tile_data__tile_info__tile_row = tile_data->tile_info.tile_row;
  // features->tile_data__tile_info__tile_col = tile_data->tile_info.tile_col;
  //
  // // tile_data->firstpass_top_mv
  // features->tile_data__firstpass_top_mv__row = tile_data->firstpass_top_mv.row;
  // features->tile_data__firstpass_top_mv__col = tile_data->firstpass_top_mv.col;

  // args
  // features->args__ref_frame_cost = args->ref_frame_cost;
  // features->args__single_comp_cost = args->single_comp_cost;
  // features->args__skip_ifs = args->skip_ifs;
  // features->args__start_mv_cnt = args->start_mv_cnt;
  // features->args__interp_filter_stats_idx = args->interp_filter_stats_idx;
  // features->args__wedge_index = args->wedge_index;
  // features->args__wedge_sign = args->wedge_sign;
  // features->args__diffwtd_index = args->diffwtd_index;
  // features->args__best_pred_sse = args->best_pred_sse;
}
#endif  // LEONARDO_COLLECT_FEATURES

#if LEONARDO_GWMC_MODELO
// monta as 30 features do modelo gwmc_folds_linear, na ordem da tabela
// gwmc_folds_linear_coef, com as mesmas expressões de collect_features
// (valores brutos, a transformação asinh/padronização fica no modelo);
// devolve 0 se faltar algum ponteiro (ex.: encode de 1 passada); nesse caso
// a busca do GWMC roda normalmente.
static int gwmc_monta_features(const AV1_COMP *cpi, double *f) {
  const MACROBLOCK *x = &cpi->td.mb;
  const MACROBLOCKD *xd = &x->e_mbd;
  const AV1_PRIMARY *ppi = cpi->ppi;
  const FIRSTPASS_STATS *tot = &ppi->twopass.firstpass_info.total_stats;
  const FIRSTPASS_STATS *in = cpi->twopass_frame.stats_in;
  if (in == NULL || ppi->tpl_sb_rdmult_scaling_factors == NULL) return 0;

  f[0] = ppi->twopass.kf_zeromotion_pct;
  f[1] = ppi->p_rc.rate_error_estimate;
  f[2] = x->cnt_zeromv;
  f[3] = ppi->filter_level_v;
  f[4] = ppi->p_rc.num_regions;
  f[5] = tot->MVc;
  f[6] = tot->pcnt_inter;
  f[7] = ppi->p_rc.rolling_target_bits;
  f[8] = x->palette_pixels;
  f[9] = ppi->p_rc.kf_boost;
  f[10] = xd->width;
  f[11] = ppi->filter_level_u;
  f[12] = tot->mvr_abs;
  f[13] = cpi->tf_ctx.num_frames;
  f[14] = cpi->tf_ctx.noise_levels[1];
  f[15] = tot->pcnt_second_ref;
  f[16] = ppi->twopass.modified_error_max;
  f[17] = in->intra_error;
  f[18] = (double)ppi->p_rc.total_actual_bits;
  f[19] = cpi->gf_frame_index;
  f[20] = cpi->framerate;
  f[21] = tot->MVr;
  f[22] = ppi->twopass.rolling_arf_group_actual_bits;
  f[23] = xd->mi_row;
  f[24] = in->cor_coeff;
  f[25] = ppi->tpl_sb_rdmult_scaling_factors[0];
  f[26] = in->raw_error_stdev;
  f[27] = cpi->common.features.allow_high_precision_mv;
  f[28] = xd->bd;
  f[29] = tot->pcnt_neutral;
  return 1;
}

#if LEONARDO_GWMC_DEBUG
// conferência: uma linha por chamada com quadro, referência, as 30 features e
// a probabilidade. abre com "a" (acrescenta): apague o arquivo antes de rodar.
static void gwmc_debug_grava(const AV1_COMP *cpi, int frame, const double *f,
                             double p) {
  FILE *arq = fopen("gwmc_debug.csv", "a");
  if (arq == NULL) return;
  fprintf(arq, "%u,%d", cpi->common.current_frame.frame_number, frame);
  for (int i = 0; i < GWMC_FOLDS_LINEAR_N_FEATURES; i++)
    fprintf(arq, ",%.17g", f[i]);
  fprintf(arq, ",%.17g\n", p);
  fclose(arq);
}
#endif  // LEONARDO_GWMC_DEBUG
#endif  // LEONARDO_GWMC_MODELO

// For the given reference frame, computes the global motion parameters for
// different motion models and finds the best.
static inline void compute_global_motion_for_ref_frame(
    AV1_COMP *cpi, struct aom_internal_error_info *error_info,
    YV12_BUFFER_CONFIG *ref_buf[REF_FRAMES], int frame,
    MotionModel *motion_models, uint8_t *segment_map, const int segment_map_w,
    const int segment_map_h, const WarpedMotionParams *ref_params) {
  AV1_COMMON *const cm = &cpi->common;
  MACROBLOCKD *const xd = &cpi->td.mb.e_mbd;
  int src_width = cpi->source->y_crop_width;
  int src_height = cpi->source->y_crop_height;
  int src_stride = cpi->source->y_stride;
  assert(ref_buf[frame] != NULL);
  int bit_depth = cpi->common.seq_params->bit_depth;
  GlobalMotionMethod global_motion_method = default_global_motion_method;
  int downsample_level = cpi->sf.gm_sf.downsample_level;
  int num_refinements = cpi->sf.gm_sf.num_refinement_steps;
  int gm_erroradv_tr_level = cpi->sf.gm_sf.gm_erroradv_tr_level;
  bool mem_alloc_failed = false;

  assert(gm_erroradv_tr_level < 3);
  // Select the best model based on fractional error reduction.
  // By initializing this to erroradv_tr, the same logic which is used to
  // select the best model will automatically filter out any model which
  // doesn't meet the required quality threshold

  // aqui é bem onde o william mexeu no tcc dele, o ideal seria que fosse niveis
  // acima disso
  double best_erroradv = erroradv_tr[gm_erroradv_tr_level];
  for (TransformationType model = FIRST_GLOBAL_TRANS_TYPE;
       model <= LAST_GLOBAL_TRANS_TYPE; ++model) {
    // o intuito é pre dizer se posso ou não pular a ferramenta

#if LEONARDO_COLLECT_FEATURES
    struct features_interp_filters features;
    collect_init(&features);

    const AV1_COMMON *const cm = &cpi->common;
    const int num_planes = av1_num_planes(cm);
    MB_MODE_INFO *mbmi = xd->mi[0];
    MACROBLOCK *x = &cpi->td.mb;

    // features.filter_idx = filter_idx;
    // features.bsize = block_size(bsize);
    // features.skip_pred = skip_pred;
    // features.num_planes = num_planes;
    // features.tmp_rs = tmp_rs;
    // features.min_rd = min_rd;
    // features.switchable_rate = *switchable_rate;
    // features.rd = *rd;
    // features.last_best__as_filters__x_filter = last_best.as_filters.x_filter;
    // features.last_best__as_filters__y_filter = last_best.as_filters.y_filter;
    collect_features(&features, x, xd, mbmi, cpi);
#endif  // LEONARDO_COLLECT_FEATURES

#if LEONARDO_COLLECT_FEATURES  // quero saber se executou ou não
    collect_finalize(&features);
#endif  // LEONARDO_COLLECT_FEATURES

#if LEONARDO_GWMC_MODELO

    // o modelo gwmc_folds_linear: se a probabilidade de descarte passar do
    // limiar, pula a busca do GWMC para esta referência. não precisa zerar
    // nada: update_valid_ref_frames_for_gm() já deixou
    // cm->global_motion[frame] = default_warp_params.
    {
      double gwmc_f[GWMC_FOLDS_LINEAR_N_FEATURES];
      if (gwmc_monta_features(cpi, gwmc_f)) {
#if CONFIG_COLLECT_COMPONENT_TIMING
        start_timing(cpi, av1_compute_gm_leonardo);
#endif
        const double gwmc_p = gwmc_folds_linear_prob(gwmc_f);
#if CONFIG_COLLECT_COMPONENT_TIMING
        end_timing(cpi, av1_compute_gm_leonardo);
#endif
#if LEONARDO_GWMC_DEBUG
        gwmc_debug_grava(cpi, frame, gwmc_f, gwmc_p);
#endif
        if (gwmc_p >= LEONARDO_GWMC_LIMIAR) continue;
      }
    }

#endif  // LEONARDO_GWMC_MODELO

    // da pra coletar as features aqui
    // varios lugares tem continue, ou seja, nao ta executando a ferramenta, ta
    // pulando, da pra finalizar a coleta em todos os continues e dai dizer que
    // o skip foi 1 e nao foi usada uma opção é coletar elas aqui dentro, tendo
    // acesso se pulou ou não, mas eu também tenho acesso as com mais nível no
    // topo e qndo o modelo estiver treinado eu posso aplicar ele no topo e pula
    // arvore e pular certas coisas se eu coletar aqui e pular aqui, to
    // executando tudo acima e pulando oq ta abaixo mas se eu treinar aqui e
    // pular la em cima, vou pular tudo oq ta acima e abaixo


    if (!aom_compute_global_motion(model, cpi->source, ref_buf[frame],
                                   bit_depth, global_motion_method,
                                   downsample_level, motion_models,
                                   RANSAC_NUM_MOTIONS, &mem_alloc_failed)) {
      if (mem_alloc_failed) {
        aom_internal_error(error_info, AOM_CODEC_MEM_ERROR,
                           "Failed to allocate global motion buffers");
      }

      COLETA_FINALIZA(features, 1);
      continue;
    }

    for (int i = 0; i < RANSAC_NUM_MOTIONS; ++i) {
      if (motion_models[i].num_inliers == 0) {
        COLETA_FINALIZA(features, 1);
        continue;
      }

      WarpedMotionParams tmp_wm_params;
      av1_convert_model_to_params(motion_models[i].params, &tmp_wm_params);

      // Check that the generated model is warp-able
      if (!av1_get_shear_params(&tmp_wm_params)) {
        COLETA_FINALIZA(features, 1);
        continue;
      }

      // Skip models that we won't use (IDENTITY or TRANSLATION)
      //
      // For IDENTITY type models, we don't need to evaluate anything because
      // all the following logic is effectively comparing the estimated model
      // to an identity model.
      //
      // For TRANSLATION type global motion models, gm_get_motion_vector() gives
      // the wrong motion vector (see comments in that function for details).
      // As translation-type models do not give much gain, we can avoid this bug
      // by never choosing a TRANSLATION type model
      if (tmp_wm_params.wmtype <= TRANSLATION) {
        COLETA_FINALIZA(features, 1);
        continue;
      }

      av1_compute_feature_segmentation_map(
          segment_map, segment_map_w, segment_map_h, motion_models[i].inliers,
          motion_models[i].num_inliers);

      int64_t ref_frame_error = av1_segmented_frame_error(
          is_cur_buf_hbd(xd), xd->bd, ref_buf[frame]->y_buffer,
          ref_buf[frame]->y_stride, cpi->source->y_buffer, src_stride,
          src_width, src_height, segment_map, segment_map_w);

      if (ref_frame_error == 0) {
        COLETA_FINALIZA(features, 1);
        continue;
      }

      // aqui é onde ele pula, da pra tentar pular o proprio compute motion
      // preciso entender qndo pular
      // eu nao quero prever se vai dar erro, quero prever se é ruim

      const int64_t warp_error = av1_refine_integerized_param(
          &tmp_wm_params, tmp_wm_params.wmtype, is_cur_buf_hbd(xd), xd->bd,
          ref_buf[frame]->y_buffer, ref_buf[frame]->y_crop_width,
          ref_buf[frame]->y_crop_height, ref_buf[frame]->y_stride,
          cpi->source->y_buffer, src_width, src_height, src_stride,
          num_refinements, ref_frame_error, segment_map, segment_map_w,
          erroradv_tr[gm_erroradv_tr_level]);

      // av1_refine_integerized_param() can return a simpler model type than
      // its input, so re-check model type here
      if (tmp_wm_params.wmtype <= TRANSLATION) {
        COLETA_FINALIZA(features, 1);
        continue;
      }

      double erroradvantage = (double)warp_error / ref_frame_error;

      // Check that the model signaling cost is not too high
      if (!av1_is_enough_erroradvantage(
              erroradvantage,
              gm_get_params_cost(&tmp_wm_params, ref_params,
                                 cm->features.allow_high_precision_mv),
              erroradv_tr[gm_erroradv_tr_level])) {
        COLETA_FINALIZA(features, 1);
        continue;
      }

      // se aqui for sim, a ferramenta foi usada
      // aqui dentro é um bom lugar pra dizer que foi usado e colocar skip 0

      if (erroradvantage < best_erroradv) {
        // da pra colocar aqui o skip e dizer que a ferramenta foi selecionada
        // mas o ideal seria até fora disso e nem entrar no for
        // meu modelo precisa prever qual vai ser a decisão la na frente
        best_erroradv = erroradvantage;
        // Save the wm_params modified by
        // av1_refine_integerized_param() rather than motion index to
        // avoid rerunning refine() below.
        memcpy(&(cm->global_motion[frame]), &tmp_wm_params,
               sizeof(WarpedMotionParams));
        COLETA_FINALIZA(features, 0);
      }
    }
  }
}

// Computes global motion for the given reference frame.
void av1_compute_gm_for_valid_ref_frames(
    AV1_COMP *cpi, struct aom_internal_error_info *error_info,
    YV12_BUFFER_CONFIG *ref_buf[REF_FRAMES], int frame,
    MotionModel *motion_models, uint8_t *segment_map, int segment_map_w,
    int segment_map_h) {
  AV1_COMMON *const cm = &cpi->common;
  const WarpedMotionParams *ref_params =
      cm->prev_frame ? &cm->prev_frame->global_motion[frame]
                     : &default_warp_params;

  compute_global_motion_for_ref_frame(cpi, error_info, ref_buf, frame,
                                      motion_models, segment_map, segment_map_w,
                                      segment_map_h, ref_params);
}

// Loops over valid reference frames and computes global motion estimation.
static inline void compute_global_motion_for_references(
    AV1_COMP *cpi, YV12_BUFFER_CONFIG *ref_buf[REF_FRAMES],
    FrameDistPair reference_frame[REF_FRAMES - 1], int num_ref_frames,
    MotionModel *motion_models, uint8_t *segment_map, const int segment_map_w,
    const int segment_map_h) {
  AV1_COMMON *const cm = &cpi->common;
  struct aom_internal_error_info *const error_info =
      cpi->td.mb.e_mbd.error_info;
  // Compute global motion w.r.t. reference frames starting from the nearest ref
  // frame in a given direction.
  for (int frame = 0; frame < num_ref_frames; frame++) {
    int ref_frame = reference_frame[frame].frame;
    av1_compute_gm_for_valid_ref_frames(cpi, error_info, ref_buf, ref_frame,
                                        motion_models, segment_map,
                                        segment_map_w, segment_map_h);
    // If global motion w.r.t. current ref frame is
    // INVALID/TRANSLATION/IDENTITY, skip the evaluation of global motion w.r.t
    // the remaining ref frames in that direction.
    if (cpi->sf.gm_sf.prune_ref_frame_for_gm_search &&
        cm->global_motion[ref_frame].wmtype <= TRANSLATION)
      break;
  }
}

// Compares the distance in 'a' and 'b'. Returns 1 if the frame corresponding to
// 'a' is farther, -1 if the frame corresponding to 'b' is farther, 0 otherwise.
static int compare_distance(const void *a, const void *b) {
  const int diff =
      ((FrameDistPair *)a)->distance - ((FrameDistPair *)b)->distance;
  if (diff > 0)
    return 1;
  else if (diff < 0)
    return -1;
  return 0;
}

static int disable_gm_search_based_on_stats(const AV1_COMP *const cpi) {
  int is_gm_present = 1;

  // Check number of GM models only in GF groups with ARF frames. GM param
  // estimation is always done in the case of GF groups with no ARF frames (flat
  // gops)
  if (cpi->ppi->gf_group.arf_index > -1) {
    // valid_gm_model_found is initialized to INT32_MAX in the beginning of
    // every GF group.
    // Therefore, GM param estimation is always done for all frames until
    // at least 1 frame each of ARF_UPDATE, INTNL_ARF_UPDATE and LF_UPDATE are
    // encoded in a GF group For subsequent frames, GM param estimation is
    // disabled, if no valid models have been found in all the three update
    // types.
    is_gm_present = (cpi->ppi->valid_gm_model_found[ARF_UPDATE] != 0) ||
                    (cpi->ppi->valid_gm_model_found[INTNL_ARF_UPDATE] != 0) ||
                    (cpi->ppi->valid_gm_model_found[LF_UPDATE] != 0);
  }
  return !is_gm_present;
}

// Prunes reference frames for global motion estimation based on the speed
// feature 'gm_search_type'.
static int do_gm_search_logic(SPEED_FEATURES *const sf, int frame) {
  (void)frame;
  switch (sf->gm_sf.gm_search_type) {
    case GM_FULL_SEARCH: return 1;
    case GM_REDUCED_REF_SEARCH_SKIP_L2_L3:
      return !(frame == LAST2_FRAME || frame == LAST3_FRAME);
    case GM_REDUCED_REF_SEARCH_SKIP_L2_L3_ARF2:
      return !(frame == LAST2_FRAME || frame == LAST3_FRAME ||
               (frame == ALTREF2_FRAME));
    case GM_SEARCH_CLOSEST_REFS_ONLY: return 1;
    case GM_DISABLE_SEARCH: return 0;
    default: assert(0);
  }
  return 1;
}

// Populates valid reference frames in past/future directions in
// 'reference_frames' and their count in 'num_ref_frames'.
static inline void update_valid_ref_frames_for_gm(
    AV1_COMP *cpi, YV12_BUFFER_CONFIG *ref_buf[REF_FRAMES],
    FrameDistPair reference_frames[MAX_DIRECTIONS][REF_FRAMES - 1],
    int *num_ref_frames) {
  AV1_COMMON *const cm = &cpi->common;
  int *num_past_ref_frames = &num_ref_frames[0];
  int *num_future_ref_frames = &num_ref_frames[1];
  const GF_GROUP *gf_group = &cpi->ppi->gf_group;
  int ref_pruning_enabled = is_frame_eligible_for_ref_pruning(
      gf_group, cpi->sf.inter_sf.selective_ref_frame, 1, cpi->gf_frame_index);
  int cur_frame_gm_disabled = 0;
  int pyr_lvl = cm->cur_frame->pyramid_level;

  if (cpi->sf.gm_sf.disable_gm_search_based_on_stats) {
    cur_frame_gm_disabled = disable_gm_search_based_on_stats(cpi);
  }

  for (int frame = ALTREF_FRAME; frame >= LAST_FRAME; --frame) {
    const MV_REFERENCE_FRAME ref_frame[2] = { frame, NONE_FRAME };
    RefCntBuffer *buf = get_ref_frame_buf(cm, frame);
    const int ref_disabled =
        !(cpi->ref_frame_flags & av1_ref_frame_flag_list[frame]);
    ref_buf[frame] = NULL;
    cm->global_motion[frame] = default_warp_params;
    // Skip global motion estimation for invalid ref frames
    if (buf == NULL ||
        (ref_disabled && cpi->sf.hl_sf.recode_loop != DISALLOW_RECODE)) {
      continue;
    } else {
      ref_buf[frame] = &buf->buf;
    }

    int prune_ref_frames =
        ref_pruning_enabled &&
        prune_ref_by_selective_ref_frame(cpi, NULL, ref_frame,
                                         cm->cur_frame->ref_display_order_hint);
    int ref_pyr_lvl = buf->pyramid_level;

    if (ref_buf[frame]->y_crop_width == cpi->source->y_crop_width &&
        ref_buf[frame]->y_crop_height == cpi->source->y_crop_height &&
        do_gm_search_logic(&cpi->sf, frame) && !prune_ref_frames &&
        ref_pyr_lvl <= pyr_lvl && !cur_frame_gm_disabled) {
      assert(ref_buf[frame] != NULL);
      const int relative_frame_dist = av1_encoder_get_relative_dist(
          buf->display_order_hint, cm->cur_frame->display_order_hint);
      // Populate past and future ref frames.
      // reference_frames[0][] indicates past direction and
      // reference_frames[1][] indicates future direction.
      if (relative_frame_dist == 0) {
        // Skip global motion estimation for frames at the same nominal instant.
        // This will generally be either a "real" frame coded against a
        // temporal filtered version, or a higher spatial layer coded against
        // a lower spatial layer. In either case, the optimal motion model will
        // be IDENTITY, so we don't need to search explicitly.
      } else if (relative_frame_dist < 0) {
        reference_frames[0][*num_past_ref_frames].distance =
            abs(relative_frame_dist);
        reference_frames[0][*num_past_ref_frames].frame = frame;
        (*num_past_ref_frames)++;
      } else {
        reference_frames[1][*num_future_ref_frames].distance =
            abs(relative_frame_dist);
        reference_frames[1][*num_future_ref_frames].frame = frame;
        (*num_future_ref_frames)++;
      }
    }
  }
}

// Initializes parameters used for computing global motion.
static inline void setup_global_motion_info_params(AV1_COMP *cpi) {
  GlobalMotionInfo *const gm_info = &cpi->gm_info;
  YV12_BUFFER_CONFIG *source = cpi->source;

  gm_info->segment_map_w =
      (source->y_crop_width + WARP_ERROR_BLOCK - 1) >> WARP_ERROR_BLOCK_LOG;
  gm_info->segment_map_h =
      (source->y_crop_height + WARP_ERROR_BLOCK - 1) >> WARP_ERROR_BLOCK_LOG;

  memset(gm_info->reference_frames, -1,
         sizeof(gm_info->reference_frames[0][0]) * MAX_DIRECTIONS *
             (REF_FRAMES - 1));
  av1_zero(gm_info->num_ref_frames);

  // Populate ref_buf for valid ref frames in global motion
  update_valid_ref_frames_for_gm(cpi, gm_info->ref_buf,
                                 gm_info->reference_frames,
                                 gm_info->num_ref_frames);

  // Sort the past and future ref frames in the ascending order of their
  // distance from the current frame. reference_frames[0] => past direction
  // and reference_frames[1] => future direction.
  qsort(gm_info->reference_frames[0], gm_info->num_ref_frames[0],
        sizeof(gm_info->reference_frames[0][0]), compare_distance);
  qsort(gm_info->reference_frames[1], gm_info->num_ref_frames[1],
        sizeof(gm_info->reference_frames[1][0]), compare_distance);

  if (cpi->sf.gm_sf.gm_search_type == GM_SEARCH_CLOSEST_REFS_ONLY) {
    // Filter down to the nearest two ref frames.
    // Prefer one past and one future ref over two past refs, even if
    // the second past ref is closer
    if (gm_info->num_ref_frames[1] > 0) {
      gm_info->num_ref_frames[0] = AOMMIN(gm_info->num_ref_frames[0], 1);
      gm_info->num_ref_frames[1] = AOMMIN(gm_info->num_ref_frames[1], 1);
    } else {
      gm_info->num_ref_frames[0] = AOMMIN(gm_info->num_ref_frames[0], 2);
    }
  }
}

// Computes global motion w.r.t. valid reference frames.
static inline void global_motion_estimation(AV1_COMP *cpi) {
  GlobalMotionInfo *const gm_info = &cpi->gm_info;
  GlobalMotionData *gm_data = &cpi->td.gm_data;

  // Compute global motion w.r.t. past reference frames and future reference
  // frames
  for (int dir = 0; dir < MAX_DIRECTIONS; dir++) {
    if (gm_info->num_ref_frames[dir] > 0)
      compute_global_motion_for_references(
          cpi, gm_info->ref_buf, gm_info->reference_frames[dir],
          gm_info->num_ref_frames[dir], gm_data->motion_models,
          gm_data->segment_map, gm_info->segment_map_w, gm_info->segment_map_h);
  }
}

// Global motion estimation for the current frame is computed.This computation
// happens once per frame and the winner motion model parameters are stored in
// cm->cur_frame->global_motion.
void av1_compute_global_motion_facade(AV1_COMP *cpi) {
  AV1_COMMON *const cm = &cpi->common;
  GlobalMotionInfo *const gm_info = &cpi->gm_info;

  if (cpi->oxcf.tool_cfg.enable_global_motion) {
    if (cpi->gf_frame_index == 0) {
      for (int i = 0; i < FRAME_UPDATE_TYPES; i++) {
        cpi->ppi->valid_gm_model_found[i] = INT32_MAX;
#if CONFIG_FPMT_TEST
        if (cpi->ppi->fpmt_unit_test_cfg == PARALLEL_SIMULATION_ENCODE)
          cpi->ppi->temp_valid_gm_model_found[i] = INT32_MAX;
#endif
      }
    }
  }

  if (cpi->common.current_frame.frame_type == INTER_FRAME && cpi->source &&
      cpi->oxcf.tool_cfg.enable_global_motion && !gm_info->search_done &&
      cpi->sf.gm_sf.gm_search_type != GM_DISABLE_SEARCH) {
    setup_global_motion_info_params(cpi);
    // Terminate early if the total number of reference frames is zero.
    if (cpi->gm_info.num_ref_frames[0] || cpi->gm_info.num_ref_frames[1]) {
      gm_alloc_data(cpi, &cpi->td.gm_data);
      if (cpi->mt_info.num_workers > 1)
        av1_global_motion_estimation_mt(cpi);
      else
        global_motion_estimation(cpi);
      gm_dealloc_data(&cpi->td.gm_data);
      gm_info->search_done = 1;
    }
  }
  memcpy(cm->cur_frame->global_motion, cm->global_motion,
         sizeof(cm->cur_frame->global_motion));
}
