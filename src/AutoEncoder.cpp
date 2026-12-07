
#include "AutoEncoder.hpp"
#include <algorithm>
#include <memory>

#define Epsilon 0.00000000000000000000000000001


void Autoencoder(DataType* DataIn,
                 unsigned int* DataDimensionP,
                 unsigned int* HiddenDimensionP,
                 unsigned int* TrainingSizeP,
                 DataType* EncWeights,
                 DataType* DecWeights,
                 CoeffType* LearningRateP,
                 CoeffType* MomentumP,
                 DataType* DataOut,
                 DataType* ErrorP)
{
	#pragma HLS INTERFACE s_axilite port=return bundle=CONTROL_BUS

	#pragma HLS INTERFACE mode=m_axi port=DataIn offset=slave bundle=gmem depth=(MAX_INPUT_DIMENSION * MAX_SAMPLES)
	#pragma HLS INTERFACE mode=m_axi port=DataOut offset=slave bundle=gmem depth=(MAX_INPUT_DIMENSION * MAX_SAMPLES)
	#pragma HLS INTERFACE mode=m_axi port=EncWeights offset=slave bundle=gmem depth=MAX_WEIGHTS_SIZE
	#pragma HLS INTERFACE mode=m_axi port=DecWeights offset=slave bundle=gmem depth=MAX_WEIGHTS_SIZE
	#pragma HLS INTERFACE mode=m_axi port=ErrorP offset=slave bundle=gmem depth=MAX_EPOCHS

	#pragma HLS INTERFACE mode=s_axilite port=HiddenDimensionP bundle=CONTROL_BUS
	#pragma HLS INTERFACE mode=s_axilite port=DataDimensionP bundle=CONTROL_BUS
	#pragma HLS INTERFACE mode=s_axilite port=TrainingSizeP bundle=CONTROL_BUS
	#pragma HLS INTERFACE mode=s_axilite port=DataIn bundle=CONTROL_BUS
	#pragma HLS INTERFACE mode=s_axilite port=DataOut bundle=CONTROL_BUS
	#pragma HLS INTERFACE mode=s_axilite port=EncWeights bundle=CONTROL_BUS
	#pragma HLS INTERFACE mode=s_axilite port=DecWeights bundle=CONTROL_BUS
	#pragma HLS INTERFACE mode=s_axilite port=LearningRateP bundle=CONTROL_BUS
	#pragma HLS INTERFACE mode=s_axilite port=MomentumP bundle=CONTROL_BUS
	#pragma HLS INTERFACE mode=s_axilite port=ErrorP bundle=CONTROL_BUS

    unsigned int DataDimension = *DataDimensionP;
    unsigned int HiddenDimension = *HiddenDimensionP;
    unsigned int TrainingSize = *TrainingSizeP;

    unsigned int FullDimension = DataDimension * HiddenDimension;

    CoeffType LearningRate = *LearningRateP;
    CoeffType Momentum = *MomentumP;

    // Local weight and activation buffers

    DataType EncoderWeights[MAX_WEIGHTS_SIZE];
    DataType DecoderWeights[MAX_WEIGHTS_SIZE];

    DataType InputValues[MAX_INPUT_DIMENSION];
    DataType OutputValues[MAX_INPUT_DIMENSION];
    DataType HiddenValues[MAX_HIDDEN_DIMENSION];

    DataType PrevEncoderWeightChanges[MAX_FULL_DIM] = {0};
    DataType EncoderWeightChanges[MAX_FULL_DIM] = {0};

    DataType PrevDecoderWeightChanges[MAX_FULL_DIM] = {0};
    DataType DecoderWeightChanges[MAX_FULL_DIM] = {0};

    DataType TotalErrorDeltas[MAX_FULL_DIM] = {0};
    DataType Deltas[MAX_INPUT_DIMENSION] = {0};

    DataType Error = 0.0;

	#pragma HLS ARRAY_PARTITION variable=InputValues complete
	#pragma HLS ARRAY_PARTITION variable=OutputValues complete
	#pragma HLS ARRAY_PARTITION variable=HiddenValues complete

    // Load initial weights from DDR

    for (int i = 0; i < FullDimension; ++i)
    {
        EncoderWeights[i] = EncWeights[i];
        DecoderWeights[i] = DecWeights[i];
    }

    // Training

    for (int epochs = 0; epochs < MAX_EPOCHS; ++epochs)
    {
        DataType EpochError = 0.0;

        for (int s = 0; s < TrainingSize; ++s)
        {
            // Load one sample from DDR

            for (int d = 0; d < DataDimension; ++d)
            {
                InputValues[d] = DataIn[s * DataDimension + d];
            }

            // Forward propagation

            FeedForward(InputValues,
                        DataDimension,
                        HiddenDimension,
                        EncoderWeights,
                        DecoderWeights,
                        OutputValues,
                        HiddenValues,
                        &Error);

            // Accumulate reconstruction error

            EpochError += Error;

            // Back propagation and weight updates

            BackPropagate(InputValues,
                          HiddenValues,
                          DataDimension,
                          HiddenDimension,
                          EncoderWeights,
                          DecoderWeights,
                          PrevEncoderWeightChanges,
                          EncoderWeightChanges,
                          PrevDecoderWeightChanges,
                          DecoderWeightChanges,
                          TotalErrorDeltas,
                          Deltas,
                          LearningRate,
                          Momentum,
                          OutputValues);
        }

        // Average error per feature per sample

        ErrorP[epochs] =
            EpochError / (TrainingSize * DataDimension);

#ifndef __SYNTHESIS__
        printf("%d %f\n", epochs, (double)ErrorP[epochs]);
#endif
    }

    // Copy final trained weights back to DDR

    for (int i = 0; i < FullDimension; ++i)
    {
        EncWeights[i] = EncoderWeights[i];
        DecWeights[i] = DecoderWeights[i];
    }

    // Final reconstruction using trained weights

    for (int s = 0; s < TrainingSize; ++s)
    {
        for (int d = 0; d < DataDimension; ++d)
        {
            InputValues[d] = DataIn[s * DataDimension + d];
        }

        FeedForward(InputValues,
                    DataDimension,
                    HiddenDimension,
                    EncoderWeights,
                    DecoderWeights,
                    OutputValues,
                    HiddenValues,
                    &Error);

        for (int d = 0; d < DataDimension; ++d)
        {
            DataOut[s * DataDimension + d] =
                OutputValues[d];
        }
    }
}


void FeedForward(DataType InputValues[],
				 unsigned int DataDimension, unsigned int  HiddenDimension,
				 DataType EncoderWeights[], DataType DecoderWeights[],
				 DataType OutputValues[],
				 DataType HiddenValues[], DataType* Error)
{

	#pragma HLS ARRAY_PARTITION variable=HiddenValues type=complete
	#pragma HLS ARRAY_PARTITION variable=EncoderWeights type=complete
	#pragma HLS ARRAY_PARTITION variable=DecoderWeights type=complete
	#pragma HLS ARRAY_PARTITION variable=InputValues  type=complete
	#pragma HLS ARRAY_PARTITION variable=OutputValues type=complete

	//printf("%d %d \n", DataDimension, HiddenDimension);

	// encoder
	Loop1:
	for (int h = 0; h < HiddenDimension; h++)
	{
		DataType total = 0.0;
		Loop11:
		for (int d = 0; d < DataDimension; d++)
		{
			//#pragma HLS PIPELINE off
			unsigned int Offset = h*DataDimension + d;
			total += (EncoderWeights[Offset] * InputValues[d]);
			//printf("1. Offset = %d i = %d %f %f %f \n ", Offset, i, InputValues[i], EncoderWeights[Offset],  total);

		}
		HiddenValues[h] = static_cast<DataType>(sigmoid(total)); //total is a dependency - cannot be pipelined
	}

	// decoder
	DataType TotalError = 0.0;
	Loop2:
	for (int d = 0; d < DataDimension; d++)
	{
		#pragma HLS PIPELINE off

		DataType total = 0.0f;
		Loop21:
		for (int h = 0; h < HiddenDimension; h++)
		{
			#pragma HLS PIPELINE off
			unsigned int Offset = d*HiddenDimension + h;
			total += (DecoderWeights[Offset] * HiddenValues[h]);
			//printf("2. Offset = %d i = %d %f %f %f \n ", Offset, i, DecoderWeights[Offset], HiddenValues[i], total);
		}
		#pragma HLS PIPELINE off
		OutputValues[d] = static_cast<DataType>(sigmoid(total)); //total is a dependency - cannot be pipelined
		//printf("Output[%d] = %f \n", j, OutputValues[j]);
		TotalError += static_cast<DataType>(squareError(OutputValues[d], InputValues[d]));
		//printf(" TotalError = %f j = %d ==> %f \n", TotalError, d , OutputValues[d]);
	}


	*Error = TotalError;
	//printf(" Error = %f TotalError = %f\n", *Error, TotalError);
}

void BackPropagate(	DataType InputValues[], DataType HiddenValues[],
				    unsigned int DataDimension, unsigned int HiddenDimension,
					DataType EncoderWeights[], DataType DecoderWeights[],
					DataType PrevEncoderWeightChanges[], DataType EncoderWeightChanges[],
					DataType PrevDecoderWeightChanges[], DataType DecoderWeightChanges[],
					DataType TotalErrorDeltas[], DataType Deltas[],
					CoeffType  LearningRate, CoeffType Momentum,
					DataType OutputValues[])
{

	#pragma HLS DATAFLOW

	BackPropagateDecoderWeightChanges( InputValues, HiddenValues,
									   DataDimension, HiddenDimension,
									   DecoderWeightChanges,
									   Deltas,
									   OutputValues);

	BackPropagateEncoderWeightsChanges( InputValues, HiddenValues,
										DataDimension, HiddenDimension,
										DecoderWeights,
										EncoderWeightChanges,
										Deltas,
										TotalErrorDeltas);

	BackPropagateEncoderWeights(DataDimension, HiddenDimension,
								EncoderWeights,
								PrevEncoderWeightChanges, EncoderWeightChanges,
								LearningRate, Momentum);

	BackPropagateDecoderWeights(DataDimension, HiddenDimension,
								DecoderWeights,
								PrevDecoderWeightChanges, DecoderWeightChanges,
								LearningRate, Momentum);
}

void BackPropagateDecoderWeightChanges( DataType InputValues[], DataType HiddenValues[],
										unsigned int DataDimension, unsigned int HiddenDimension,
										DataType DecoderWeightChanges[],
										DataType Deltas[],
										DataType OutputValues[])
{
	Loop3:
	for (unsigned int d = 0; d < DataDimension; d++)
	{
		#pragma HLS PIPELINE off

		// -(target - out)  partial derivative of error with respect to output
		DataType dEdO = OutputValues[d] - InputValues[d];
		// partial derivative of output with respect to activation
		DataType dOdN = sigmoidDerivation(OutputValues[d]);
		Deltas[d] = dEdO * dOdN;

		Loop31:
		for (unsigned int h = 0; h < HiddenDimension; h++)
		{
			#pragma HLS PIPELINE

			unsigned int Offset = d*HiddenDimension + h;
			DecoderWeightChanges[Offset] = HiddenValues[h] * Deltas[d];
			//printf("DecoderWeightChanges[%d] = %f \n", Offset, DecoderWeightChanges[Offset]);
		}
	}
}

void BackPropagateEncoderWeightsChanges(DataType InputValues[], DataType HiddenValues[],
										unsigned int DataDimension, unsigned int HiddenDimension,
										DataType DecoderWeights[],
										DataType EncoderWeightChanges[],
										DataType Deltas[],
										DataType TotalErrorDeltas[])
{
	for (unsigned int h = 0; h < HiddenDimension; h++)
	{
		TotalErrorDeltas[h] = 0;
	}

	Loop4:
	for (unsigned int d = 0; d < DataDimension; d++)
	{
		Loop41:
		for (unsigned int h = 0; h < HiddenDimension; h++)
		{
			unsigned int Offset = d*HiddenDimension + h;
			TotalErrorDeltas[h] += DecoderWeights[Offset] * Deltas[d];
		}
	}

	Loop5:
	for (unsigned int h = 0; h < HiddenDimension; h++)
	{
		DataType dActivation = sigmoidDerivation(HiddenValues[h]);

		Loop51:
		for (unsigned int d = 0; d < DataDimension; d++)
		{
			unsigned int Offset = h*DataDimension + d;

			DataType change = TotalErrorDeltas[h] * InputValues[d] * dActivation;
			EncoderWeightChanges[Offset] = change;
			//printf("EncoderWeightChanges[%d] = %f \n", Offset, EncoderWeightChanges[Offset]);
		}
	}
}

// revisit loop
void BackPropagateEncoderWeights(unsigned int DataDimension, unsigned int HiddenDimension,
								 DataType EncoderWeights[],
								 DataType PrevEncoderWeightChanges[], DataType EncoderWeightChanges[],
								 CoeffType  LearningRate, CoeffType Momentum)
{
	Loop6:
	for (unsigned int h = 0; h < HiddenDimension; h++)
	{
		Loop61:
		for (unsigned int d = 0; d < DataDimension; d++)
		{
			//#pragma HLS PIPELINE off
			unsigned int Offset = h*DataDimension + d;
			DataType prevWeightChange = PrevEncoderWeightChanges[Offset];
			DataType weightChange = LearningRate * EncoderWeightChanges[Offset] + Momentum * prevWeightChange;
			PrevEncoderWeightChanges[Offset] = weightChange;
			EncoderWeights[Offset] -= weightChange;

			//printf("!!! DecoderWeights[%d] = %f \n", Offset, DecoderWeights[Offset]);
		}
	}
}


void BackPropagateDecoderWeights(unsigned int DataDimension, unsigned int HiddenDimension,
								 DataType DecoderWeights[],
								 DataType PrevDecoderWeightChanges[], DataType DecoderWeightChanges[],
								 CoeffType  LearningRate, CoeffType Momentum)
{
	Loop7:
	for (unsigned int d = 0; d < DataDimension; d++)
	{
		Loop71:
		for (unsigned int h = 0; h < HiddenDimension; h++)
		{
			//#pragma HLS PIPELINE off
			unsigned int Offset = d*HiddenDimension + h;
			DataType prevWeightChange = PrevDecoderWeightChanges[Offset];
			DataType weightChange = LearningRate * DecoderWeightChanges[Offset] + Momentum * prevWeightChange;
			PrevDecoderWeightChanges[Offset] = weightChange;
			DecoderWeights[Offset] -= weightChange;

			//printf("!!! DecoderWeights[%d] = %f \n", Offset, DecoderWeights[Offset]);
		}
	}
}



#ifdef __SYNTHESIS__

//The sigmoid function  can assume all values in the range ]0, 1[.
DataType sigmoid(DataType d)
{
	DataType Res = 1.0 / ( 1.0 + exp(-d));
	//printf("Res(%f) = %f", d, Res);

	return 1.0 / ( 1.0 + exp(-d));
}

DataType squareError(DataType d1, DataType d2)
{
	DataType Diff = d1-d2;
	DataType P=2.0;

	//#pragma HLS PIPELINE off

	return Diff*Diff; //hls::pow(Diff, P);
}

DataType sigmoidDerivation(DataType d)
{
	//#pragma HLS PIPELINE off

	return d * (static_cast<DataType>(1.0) - d);
}

//DataType Relu(DataType d)
//{
//
//	return hls::fmax(0, d);
//}
//
//DataType ReluDerivation(DataType d)
//{
//	return d >= 0.0 ? 0.0 : 1.0;
//}

#else

//The sigmoid function  can assume all values in the range ]0, 1[.
DataType sigmoid(DataType d)
{
	DataType Res = 1.0 / ( 1.0 + exp(-d));
	//printf("Res(%f) = %f", d, Res);

	return 1.0 / ( 1.0 + exp(-d));
}

DataType squareError(DataType d1, DataType d2)
{
	DataType Diff = d1-d2;
	DataType P=2.0;

	return pow(Diff, P);
}

DataType sigmoidDerivation(DataType d)
{
	return d * (static_cast<DataType>(1.0) - d);
}

//ReLU activation function for the output layer is well suited for
//cases when the input observations xi assume a wide range of positive
//real value
DataType Relu(DataType d)
{
	return std::fmax(0, d);
}

DataType ReluDerivation(DataType d)
{
	return d >= 0.0 ? 0.0 : 1.0;
}
#endif
