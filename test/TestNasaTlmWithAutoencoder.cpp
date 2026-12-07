
#include "../src/AutoEncoder.hpp"

#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <cstdlib>
#include <ctime>
#include <chrono>
#include <random>
#include <algorithm>
#include <limits>

using namespace std;

constexpr unsigned int SMAP_INPUT_DIMENSION = 16;
constexpr unsigned int SMAP_TRAINING_SIZE = 2872;

// The HLS design must support all 2872 samples in one call.
static_assert(MAX_INPUT_DIMENSION >= SMAP_INPUT_DIMENSION,
              "MAX_INPUT_DIMENSION is too small");

static_assert(MAX_SAMPLES >= SMAP_TRAINING_SIZE,
              "MAX_SAMPLES must be at least 2872 in AutoEncoder.hpp");

vector<DataType> ReadData(const string& path)
{
    vector<DataType> data;

    std::ifstream file("C:/Users/Terence/Downloads/NASA-SMAP/SMAP_P1_train.txt");
    if (!file.is_open())
    {
        cerr << "ERROR: Could not open " << path << endl;
        return data;
    }



    string line;
    unsigned int rowCount = 0;

    while (getline(file, line))
    {
        if (line.empty())
            continue;

        stringstream ss(line);
        DataType value;
        unsigned int columnCount = 0;

        while (ss >> value)
        {
            if (columnCount >= SMAP_INPUT_DIMENSION)
            {
                cerr << "ERROR: Too many columns in row "
                     << rowCount + 1 << endl;
                return {};
            }

            data.push_back(value);
            columnCount++;
        }

        if (columnCount != SMAP_INPUT_DIMENSION)
        {
            cerr << "ERROR: Row " << rowCount + 1
                 << " contains " << columnCount
                 << " values instead of 16." << endl;
            return {};
        }

        rowCount++;
    }

    cout << "Loaded " << rowCount << " samples." << endl;

    if (rowCount != SMAP_TRAINING_SIZE)
    {
        cerr << "ERROR: Expected " << SMAP_TRAINING_SIZE
             << " samples." << endl;
        return {};
    }

    return data;
}

void InitializeWeights(
    DataType* EncoderWeights,
    DataType* DecoderWeights,
    unsigned int DataDimension,
    unsigned int HiddenDimension)
{
    for (unsigned int h = 0; h < HiddenDimension; h++)
    {
        for (unsigned int d = 0; d < DataDimension; d++)
        {
            EncoderWeights[h * DataDimension + d] =
                static_cast<DataType>(rand()) / RAND_MAX;
        }
    }

    for (unsigned int d = 0; d < DataDimension; d++)
    {
        for (unsigned int h = 0; h < HiddenDimension; h++)
        {
            DecoderWeights[d * HiddenDimension + h] =
                static_cast<DataType>(rand()) / RAND_MAX;
        }
    }
}

int main()
{
    srand(static_cast<unsigned int>(time(nullptr)));

    unsigned int DataDimension = SMAP_INPUT_DIMENSION;
    unsigned int HiddenDimension = MAX_HIDDEN_DIMENSION;

    cout << "NASA SMAP P-1 Autoencoder Training" << endl;
    cout << "==================================" << endl;

    cout << "Input dimension : " << DataDimension << endl;
    cout << "Hidden dimension: " << HiddenDimension << endl;
    cout << "Training samples: " << SMAP_TRAINING_SIZE << endl;
    cout << "Epochs          : " << MAX_EPOCHS << endl;

    // Read training data
    vector<DataType> Data =
        ReadData("SMAP_P1_train.txt");

    if (Data.empty())
        return 1;

    // Training parameters
    CoeffType LearningRate = 0.01;
    CoeffType Momentum = 0.9;

    // Allocate weights
    vector<DataType> EncoderWeights(
        DataDimension * HiddenDimension);

    vector<DataType> DecoderWeights(
        DataDimension * HiddenDimension);

    // Allocate output and error buffers
    vector<DataType> Output(
        SMAP_TRAINING_SIZE * DataDimension, 0);

    vector<DataType> EpochErrors(MAX_EPOCHS, 0);

    InitializeWeights(
        EncoderWeights.data(),
        DecoderWeights.data(),
        DataDimension,
        HiddenDimension);

    cout << "Starting training..." << endl;

    auto start = chrono::high_resolution_clock::now();

    unsigned int TrainingSize = 2872;

    Autoencoder(
        Data.data(),
        &DataDimension,
        &HiddenDimension,
        &TrainingSize,             // Argument 4: unsigned int*
        EncoderWeights.data(),     // Argument 5
        DecoderWeights.data(),     // Argument 6
        &LearningRate,
        &Momentum,
        Output.data(),
        EpochErrors.data()
    );

    auto stop = chrono::high_resolution_clock::now();

    auto runtime =
        chrono::duration_cast<chrono::milliseconds>(
            stop - start).count();

    cout << endl;
    cout << "Training completed." << endl;
    cout << "Runtime: " << runtime << " ms" << endl;

    cout << endl;
    cout << "Training errors:" << endl;

    for (unsigned int e = 0; e < MAX_EPOCHS; e++)
    {
        printf("Epoch %3u | MSE = %.10f\n",
               e + 1,
               static_cast<double>(EpochErrors[e]));
    }

    cout << endl;
    cout << "End." << endl;

    return 0;
}
