#ifndef LEONARDO_GWMC_FOLDS_LINEAR_H
#define LEONARDO_GWMC_FOLDS_LINEAR_H

#define LEONARDO_GWMC_MODELO 1    /* 0 = encoder original, 1 = modelo pula o GWMC */
#define LEONARDO_GWMC_LIMIAR 0.5  /* prob. de descarte a partir da qual pula */
#define LEONARDO_GWMC_ABLATION 0  /* 1 = remove a chamada da GWMC (Ablation) */
#define LEONARDO_GWMC_DEBUG 0     /* 1 = grava features e prob em gwmc_debug.csv */

#define GWMC_FOLDS_LINEAR_N_FEATURES 30

double gwmc_folds_linear_prob(const double *x);

#endif