#include <math.h>
#include "leonardo/gwmc_folds_linear.h"

/* Modelo GWMC (train_pregw): regressao logistica sobre asinh(x) padronizado.
 * x: as 30 features em double, valores brutos (como no .csv do coletor), na ordem da tabela abaixo.
 * Devolve a probabilidade de descartar o GWMC; as notas do notebook usam o limiar 0.5. */

/* {media, escala, peso} de cada feature */
static const double gwmc_folds_linear_coef[30][3] = {
  {2.378108173577043, 1.8010102076357293, 0.2914220130837167},  /* x[0]: cpi__ppi__twopass__kf_zeromotion_pct */
  {-3.2723999786659794, 3.773171736243627, 0.19070341745330305},  /* x[1]: cpi__ppi__p_rc__rate_error_estimate */
  {6.65888751601872, 3.4368840126578473, 0.16238122765668425},  /* x[2]: x__cnt_zeromv */
  {1.3680989352462327, 1.3888102497176493, 0.15772550006977382},  /* x[3]: cpi__ppi__filter_level_v */
  {1.4635649277119454, 0.2662689409045415, 0.11513706164799939},  /* x[4]: cpi__ppi__p_rc__num_regions */
  {0.1001575541837768, 0.6501687795802424, 0.13260794511372276},  /* x[5]: cpi__ppi__twopass__firstpass_info__total_stats__MVc */
  {4.029519615371131, 0.046388825515724756, 0.16195724524573685},  /* x[6]: cpi__ppi__twopass__firstpass_info__total_stats__pcnt_inter */
  {9.083363449104601, 0.8241421082435731, 0.1601365556787643},  /* x[7]: cpi__ppi__p_rc__rolling_target_bits */
  {0.10875714395166064, 0.9691011069469663, 0.1097849916128969},  /* x[8]: x__palette_pixels */
  {7.718468318277682, 0.5100710338425541, 0.08339236743949936},  /* x[9]: cpi__ppi__p_rc__kf_boost */
  {2.4886772852363346, 0.8892606228518659, 0.06652101884478212},  /* x[10]: xd__width */
  {1.3765785230984524, 1.3787440475964596, 0.0712236556468879},  /* x[11]: cpi__ppi__filter_level_u */
  {0.9617354262669019, 0.6950246530553927, 0.08951799220372195},  /* x[12]: cpi__ppi__twopass__firstpass_info__total_stats__mvr_abs */
  {2.093273592404748, 0.30145535674419965, 0.08029237792020393},  /* x[13]: cpi__tf_ctx__num_frames */
  {0.8011011307103165, 0.40509067577129676, 0.1249901395275188},  /* x[14]: cpi__tf_ctx__noise_levels__1 */
  {2.7160701622537675, 0.5312080390797711, -0.2535126580704234},  /* x[15]: cpi__ppi__twopass__firstpass_info__total_stats__pcnt_second_ref */
  {7.8936202080693905, 0.9593704334853086, -0.20474919079363688},  /* x[16]: cpi__ppi__twopass__modified_error_max */
  {6.610485950190111, 1.0702037759324714, -0.20523419273882929},  /* x[17]: cpi__twopass_frame__stats_in__intra_error */
  {14.119543113436414, 1.5670439771174118, -0.1740095428808497},  /* x[18]: cpi__ppi__p_rc__total_actual_bits */
  {2.256743219093183, 1.0767783185627602, -0.26590486336183977},  /* x[19]: cpi__gf_frame_index */
  {4.214879947711914, 0.2576718117240044, -0.15204987349142177},  /* x[20]: cpi__framerate */
  {-0.032474888229623085, 0.41266389992863406, -0.16806468894739043},  /* x[21]: cpi__ppi__twopass__firstpass_info__total_stats__MVr */
  {12.423128466702847, 3.744401976690715, -0.17745186899272045},  /* x[22]: cpi__ppi__twopass__rolling_arf_group_actual_bits */
  {5.391471950677008, 0.6877358981242532, -0.17081225549397366},  /* x[23]: xd__mi_row */
  {0.8480981532699993, 0.04356459366146619, -0.1444051575527078},  /* x[24]: cpi__twopass_frame__stats_in__cor_coeff */
  {0.9850406136762666, 0.3851886837258307, -0.1335740901728622},  /* x[25]: cpi__ppi__tpl_sb_rdmult_scaling_factors */
  {11.606911022265477, 2.7446505664085046, -0.1536411664150981},  /* x[26]: cpi__twopass_frame__stats_in__raw_error_stdev */
  {0.5621111831704211, 0.4236283365987959, -0.07439013383107065},  /* x[27]: cpi__common__features__allow_high_precision_mv */
  {2.7952038916185726, 0.061667446934524306, -0.16987611009853162},  /* x[28]: xd__bd */
  {1.8242236249807184, 0.9150506886381604, -0.13941817984972887},  /* x[29]: cpi__ppi__twopass__firstpass_info__total_stats__pcnt_neutral */
};

double gwmc_folds_linear_prob(const double *x) {
  double soma = 0.08234941669444702;
  for (int i = 0; i < 30; i++) {
    double v = asinh(x[i]); /* log com sinal, igual ao np.arcsinh */
    soma += gwmc_folds_linear_coef[i][2] * (v - gwmc_folds_linear_coef[i][0]) / gwmc_folds_linear_coef[i][1];
  }
  return 1.0 / (1.0 + exp(-soma));
}
