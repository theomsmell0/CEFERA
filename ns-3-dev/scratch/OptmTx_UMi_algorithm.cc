#include "ns3/antenna-module.h"
#include "ns3/applications-module.h"
#include "ns3/buildings-module.h"
#include "ns3/config-store-module.h"
#include "ns3/core-module.h"
#include "ns3/flow-monitor-module.h"
#include "ns3/internet-apps-module.h"
#include "ns3/internet-module.h"
#include "ns3/mobility-module.h"
#include "ns3/nr-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/nr-phy.h"
#include "ns3/nr-ue-phy.h"
#include "ns3/nr-ue-net-device.h"
#include "ns3/nr-gnb-net-device.h"
#include "ns3/log.h"
#include "ns3/trace-helper.h"
#include "ns3/ideal-beamforming-algorithm.h"
#include <cmath>
#include <iostream>
#include <iomanip>
#include <fstream>
#include <sstream>
#include "ns3/vector.h"
#include "ns3/node.h"
#include <algorithm>
#include <vector>
#include <limits>
#include <chrono>
#include <filesystem>
#include <unistd.h>
#include <random>
#include "ns3/log.h"
#include <dlfcn.h>
#include <cstdlib>
#include <signal.h>
#include <thread>

using namespace ns3;

NS_LOG_COMPONENT_DEFINE ("CttcNrDemo");

// Function to read positions from the CSV file
bool ReadPositionsFromCSV(const std::string &filename, std::vector<Vector> &positions)
{
    std::ifstream file(filename);
    std::string line;
    
    if (!file.is_open())
    {
        std::cerr << "Failed to open file: " << filename << std::endl;
        return false;
    }
    
    std::getline(file, line);
    
    while (std::getline(file, line))
    {
        std::stringstream ss(line);
        std::string nodeStr, xStr, yStr;
        
        std::getline(ss, nodeStr, ',');
        std::getline(ss, xStr, ',');
        std::getline(ss, yStr, ',');
        
        double x = std::stod(xStr);
        double y = std::stod(yStr);

        positions.push_back(Vector(x, y, 0.0)); 
    }

    file.close();
    return true;
}
    
// =================================================================
// FUNÇÃO openResultsFile
// =================================================================
std::ofstream openResultsFile(uint32_t seed, double ringDistance) {

    uint32_t currentSeed = seed;
    
    std::string folderPath = "simulation_results/" + std::to_string(seed);
        
    if (!std::filesystem::exists(folderPath)) {
        if (!std::filesystem::create_directories(folderPath)) {
            std::cerr << "Error: Could not create directory " << folderPath << std::endl;
            exit(1);
        }
    }
    
    std::string outputFilePath = folderPath + "/" + std::to_string(seed) + ".csv";
        
    std::ofstream outFile;
    outFile.open(outputFilePath, std::ios::out); 
    
    if (!outFile.is_open()) {
        std::cerr << "Can't open file " << outputFilePath << std::endl;
        exit(1);
    }
    
    outFile.precision(10); 

    if (outFile.tellp() == 0) { 
        outFile << "ueid,txpackets,rxpackets,packetLoss,deliveryratio,throughput,latency,meanjitter,txenergy,distance,iterations,txpower,interference_dBm,total_scenario_interf_dBm\n";
    }

    return outFile;
}

double calculateSignalPower(double txPower, double distance, double frequency, double hBs, double hUt) {
    if (distance < 1.0) {
        distance = 1.0;
    }
    double losPathLoss = 32.4 + 21 * std::log10(distance/1) + 20 * std::log10(frequency/1e9) + 4.0;
    double nlosPathLoss = 22.4 + 35.3 * std::log10(distance/1) + 21.3 * std::log10(frequency/1e9) - 0.3 * (hUt - 1.5) + 7.82;
    double pathLoss = std::max(losPathLoss, nlosPathLoss);

    double signalPower = txPower - pathLoss;
    
    return signalPower; // dBm
}


// Function to calculate the minimum TxPower for a UE achieving DR >= 99%
double CalculateMinimumTxPowerForUE(double minTxPower, double maxTxPower, double frequency, double distance, 
                                    double bandwidth, double hBs, double hUt, double targetSnr, double margin, 
                                    int &outIterations, double interferenceW, double targetDr = 0.99) {

    if (distance < 1.0) {
        distance = 1.0;
    }

    const double k = 1.38e-23;  // Constante de Boltzmann (J/K)
    const double T = 290.0;     // Temperatura em Kelvin
    double noiseFigure = 5.0;   // Figura de Ruído em dB
    
    // 1. CORREÇÃO DE RUÍDO: +30 para dBm
    double noisePowerDBm = 10 * std::log10(k * T * bandwidth) + 30 + noiseFigure; 
    
    // Converte para Watts linear para somar com a interferência
    double noisePowerW = std::pow(10, (noisePowerDBm - 30) / 10.0);
    double totalFloorW = noisePowerW + interferenceW; 
    double totalFloorDBm = 10 * std::log10(totalFloorW) + 30; 

    // 2. GANHO DE ANTENA (Beamforming)
    double antennaGain = 24.0; 

    // Sensibilidade necessária no receptor
    double receiverSensitivity = totalFloorDBm + targetSnr;

    // Path Loss Models (LoS and NLoS)
    double losPathLoss = 32.4 + 21 * std::log10(distance / 1.0) + 20 * std::log10(frequency / 1e9) + 4.0;
    double nlosPathLoss = 22.4 + 35.3 * std::log10(distance / 1.0) + 21.3 * std::log10(frequency / 1e9) - 
                              0.3 * (hUt - 1.5) + 7.82;
    double pathLoss = std::max(losPathLoss, nlosPathLoss);

    // 3. CÁLCULO INICIAL (Considerando Ganho)
    double currentTxPower = receiverSensitivity + pathLoss - antennaGain + margin;
    
    // Clamp inicial
    currentTxPower = std::clamp(currentTxPower, minTxPower, maxTxPower);
    
    double stepSize = 1.0;  
    int maxIterations = 20;
    int iteration = 0;

    // Se já estourou o máximo, retorna logo
    if (currentTxPower >= maxTxPower) {
        outIterations = 0;
        return maxTxPower;
    }

    // 4. LOOP DE AJUSTE FINO
    while (iteration < maxIterations) {
        
        // Recalcula Potência Recebida (Tx - Perda + Ganho)
        double rxPowerDBm = currentTxPower - pathLoss + antennaGain;
        double rxPowerW = std::pow(10, (rxPowerDBm - 30)/10.0);
        
        // SINR Linear
        double sinr = rxPowerW / totalFloorW;

        // Cálculo de BER/PER para QPSK
        double ber = 2 * std::erfc(std::sqrt(sinr / 2)) - std::pow(std::erfc(std::sqrt(sinr / 2)), 2);
        double per = 1 - std::pow((1 - ber), 1500 * 8);
        double dr = 1 - per;

        // Ajuste de potência (Restaurado para descida padrão)
        if (dr >= targetDr) {
            currentTxPower -= stepSize;
        } else {
            currentTxPower += stepSize;
            break; 
        }

        currentTxPower = std::clamp(currentTxPower, minTxPower, maxTxPower);
        
        // Se bater no mínimo, para
        if(currentTxPower <= minTxPower) break;

        iteration++;
    }

    outIterations = iteration;
    return std::clamp(currentTxPower + stepSize, minTxPower, maxTxPower);
}

// Structure to store UE, closest gNB, and distance
struct UeToGnbInfo {
    uint32_t ueId;
    uint32_t gnbId;
    double distance;
};

std::vector<UeToGnbInfo> closestGnbResults;

// Vector to store distances for all nodes
std::vector<double> distances;

// ============================================================================
// RUN SIMULATION
// ============================================================================
void runSimulation(uint16_t gNbNum, uint16_t ueNumPergNb, double maxTxPower, double minTxPower, double ringDistance, double seed, double frequency, int argc)
{
    bool logging = false;

    // Traffic parameters:
    uint32_t udpPacketSize = 1500;
    uint32_t lambdaHT = 8333; 
    Time simTime = Seconds (3.0);
    Time udpAppStartTime = Seconds (1.0);

    // NR parameters:
    uint16_t numerologyBwp1 = 3;
    double centralFrequencyBand1 = 6.8e9; 
    double bandwidthBand1 = 400e6; 
    double hUt = 1.5; 
    double hBs = 10.0; 
    
    // RESTAURADO a pedido do orientador (Mantendo base do artigo original)
    double targetSnr = 20.0; // 20 dB
    double margin = 5.0; 
    
    if (logging) {
        LogComponentEnable ("UdpClient", LOG_LEVEL_INFO);
        LogComponentEnable ("UdpServer", LOG_LEVEL_INFO);
        LogComponentEnable ("LtePdcp", LOG_LEVEL_INFO);
    }

    Config::SetDefault ("ns3::LteRlcUm::MaxTxBufferSize", UintegerValue (999999999));

    // Helpers
    Ptr<NrPointToPointEpcHelper> epcHelper = CreateObject<NrPointToPointEpcHelper> ();
    Ptr<IdealBeamformingHelper> idealBeamformingHelper = CreateObject<IdealBeamformingHelper>();
    Ptr<NrHelper> nrHelper = CreateObject<NrHelper> ();

    nrHelper->SetBeamformingHelper (idealBeamformingHelper);
    nrHelper->SetEpcHelper (epcHelper);

    BandwidthPartInfoPtrVector allBwps;
    CcBwpCreator ccBwpCreator;
    const uint8_t numCcPerBand = 1;      

    CcBwpCreator::SimpleOperationBandConf bandConf1 (centralFrequencyBand1, bandwidthBand1, numCcPerBand, BandwidthPartInfo::UMi_StreetCanyon);
    OperationBandInfo band1 = ccBwpCreator.CreateOperationBandContiguousCc (bandConf1);

    Config::SetDefault ("ns3::ThreeGppChannelModel::UpdatePeriod",TimeValue (MilliSeconds (0)));
    nrHelper->SetChannelConditionModelAttribute ("UpdatePeriod", TimeValue (MilliSeconds (0)));
    nrHelper->SetPathlossAttribute ("ShadowingEnabled", BooleanValue (false));

    // ------------------------------------------------------------------------

    int64_t randomStream = 1;
    GridScenarioHelper gridScenario;
    gridScenario.SetRows (1);
    gridScenario.SetColumns (gNbNum);
    gridScenario.SetHorizontalBsDistance (10.0);
    gridScenario.SetVerticalBsDistance (0.0);
    gridScenario.SetBsHeight (hBs);
    gridScenario.SetUtHeight (hUt);
    gridScenario.SetSectorization (GridScenarioHelper::SINGLE);
    gridScenario.SetBsNumber (gNbNum);
    gridScenario.SetUtNumber (ueNumPergNb);
    gridScenario.SetScenarioHeight (3);
    gridScenario.SetScenarioLength (3);
    randomStream += gridScenario.AssignStreams (randomStream);
    gridScenario.CreateScenario ();

    NodeContainer ueContainer;
    ueContainer.Create(ueNumPergNb); 

    Vector gNBPosition(0.0, 0.0, hBs);
    MobilityHelper mobility;
    
    // Mobilidade Circular
    mobility.SetMobilityModel("ns3::ConstantVelocityMobilityModel");
    mobility.Install(ueContainer); 

    distances.clear();
    std::vector<double> ringRadii = {25.0, 50.0};
    
    Ptr<UniformRandomVariable> randomRingVar = CreateObject<UniformRandomVariable>();
    Ptr<UniformRandomVariable> randomAngleVar = CreateObject<UniformRandomVariable>();
    randomRingVar->SetStream(randomStream);
    randomAngleVar->SetStream(randomStream + 1);

    double orbitalSpeed = 3.0; 

    for (uint32_t i = 0; i < ueNumPergNb; ++i) {
        int ringIdx = randomRingVar->GetInteger(0, ringRadii.size() - 1);
        double r = ringRadii[ringIdx];
        double angle = randomAngleVar->GetValue(0.0, 2.0 * M_PI);
        
        // Posição Inicial
        double x = r * std::cos(angle);
        double y = r * std::sin(angle);
        
        Ptr<ConstantVelocityMobilityModel> mob = ueContainer.Get(i)->GetObject<ConstantVelocityMobilityModel>();
        mob->SetPosition(Vector(x, y, hUt));
        
        double vx = -orbitalSpeed * std::sin(angle); 
        double vy = orbitalSpeed * std::cos(angle);
        
        mob->SetVelocity(Vector(vx, vy, 0.0));
        
        distances.push_back(std::sqrt(x*x + y*y + std::pow(hUt - hBs, 2)));
        
        std::cout << "UE " << i << " Anel: " << r << "m | Movendo-se a " << orbitalSpeed << " m/s." << std::endl;
    }
    
    std::cout << "\nSimulating Mixed Rings (Motion: Circular Orbit) with " << ueNumPergNb << " UEs SIMULTANEOUSLY" << std::endl;

    std::vector<std::vector<double>> ueToUeDistances(ueContainer.GetN(), std::vector<double>(ueContainer.GetN(), 0.0));
    for (uint32_t j = 0; j < ueContainer.GetN(); ++j) {
        for (uint32_t k = 0; k < ueContainer.GetN(); ++k) {
            if (k != j) { 
                Vector p1 = ueContainer.Get(j)->GetObject<MobilityModel>()->GetPosition();
                Vector p2 = ueContainer.Get(k)->GetObject<MobilityModel>()->GetPosition();
                ueToUeDistances[j][k] = std::sqrt(std::pow(p1.x - p2.x, 2) + std::pow(p1.y - p2.y, 2));
            }
        }
    }

    // ======================================================================================
    // ALOCAÇÃO DE POTÊNCIA ITERATIVA
    // ======================================================================================
    
    std::vector<double> currentTxPowerPerUe(ueNumPergNb, minTxPower); 
    std::vector<double> finalInterferenceW(ueNumPergNb, 0.0);
    int iterationsUsed = 0;
    int convergenceSteps = 20; 
    
    std::cout << "--- Iniciando Negociação de Potência ---" << std::endl;

    for (int step = 0; step < convergenceSteps; ++step) {
        bool networkChanged = false;

        for (uint32_t j = 0; j < ueContainer.GetN(); ++j) {
            double totalInt = 0.0;
            
            // MANTIDO: Fator de Ortogonalidade de 10% (Modela a proteção do OFDMA)
            double orthogonalityFactor = 0.1;

            for (uint32_t k = 0; k < ueContainer.GetN(); ++k) {
                if (k != j) { 
                    double dist = ueToUeDistances[j][k];
                    double intPowerDbm = calculateSignalPower(currentTxPowerPerUe[k], dist, frequency, hBs, hUt);
                    totalInt += (std::pow(10, intPowerDbm / 10.0) / 1000.0) * orthogonalityFactor;
                }
            }
            finalInterferenceW[j] = totalInt;
        }

        for (uint32_t j = 0; j < ueContainer.GetN(); ++j) {
            int localIters = 0;
            double requiredDbm = CalculateMinimumTxPowerForUE(minTxPower, maxTxPower, frequency, distances[j], 
                                                            bandwidthBand1, hBs, hUt, targetSnr, margin, 
                                                            localIters, finalInterferenceW[j]);
            
            // --- INÍCIO DA MODIFICAÇÃO: AMORTECIMENTO (DAMPING) ---
            double alpha = 0.2; // Fator de amortecimento (20% de atualização por passo)
            double smoothedPower = (1.0 - alpha) * currentTxPowerPerUe[j] + (alpha * requiredDbm);

            // Verifica se a mudança amortecida é significativa
            if (std::abs(smoothedPower - currentTxPowerPerUe[j]) > 0.1) {
                currentTxPowerPerUe[j] = smoothedPower;
                networkChanged = true; 
            }
            // --- FIM DA MODIFICAÇÃO ---

            iterationsUsed = localIters;
        }

        if (!networkChanged) {
            std::cout << "  -> Equilíbrio encontrado no passo " << step << std::endl;
            break;
        }
    }
    
    double reqTxPowerDbm = currentTxPowerPerUe[0]; 
    std::cout << "  -> Potência Otimizada (Exemplo UE 0): " << reqTxPowerDbm << " dBm" << std::endl;

    // Vetor final para o CSV
    std::vector<double> interferencePerUe = finalInterferenceW;
    // ======================================================================================
    
    nrHelper->InitializeOperationBand (&band1);
    allBwps = CcBwpCreator::GetAllBwps ({band1});

    Packet::EnableChecking ();
    Packet::EnablePrinting ();

    idealBeamformingHelper->SetAttribute ("BeamformingMethod", TypeIdValue (DirectPathBeamforming::GetTypeId ()));
    epcHelper->SetAttribute ("S1uLinkDelay", TimeValue (MilliSeconds (0)));

    nrHelper->SetUeAntennaAttribute ("NumRows", UintegerValue (2));
    nrHelper->SetUeAntennaAttribute ("NumColumns", UintegerValue (4));
    nrHelper->SetUeAntennaAttribute ("AntennaElement", PointerValue (CreateObject<IsotropicAntennaModel> ()));

    nrHelper->SetGnbAntennaAttribute ("NumRows", UintegerValue (4));
    nrHelper->SetGnbAntennaAttribute ("NumColumns", UintegerValue (8));
    nrHelper->SetGnbAntennaAttribute ("AntennaElement", PointerValue (CreateObject<IsotropicAntennaModel> ()));

    uint32_t bwpIdForHighThroughput = 0;
    nrHelper->SetGnbBwpManagerAlgorithmAttribute ("NGBR_VIDEO_TCP_DEFAULT", UintegerValue (bwpIdForHighThroughput));
    nrHelper->SetUeBwpManagerAlgorithmAttribute ("NGBR_VIDEO_TCP_DEFAULT", UintegerValue (bwpIdForHighThroughput));

    NetDeviceContainer enbNetDev = nrHelper->InstallGnbDevice (gridScenario.GetBaseStations (), allBwps);
    NetDeviceContainer ueNetDev = nrHelper->InstallUeDevice (ueContainer, allBwps);

    randomStream += nrHelper->AssignStreams (enbNetDev, randomStream);
    randomStream += nrHelper->AssignStreams (ueNetDev, randomStream);
    
    // APLICAÇÃO DA POTÊNCIA CALCULADA
    nrHelper->GetGnbPhy (enbNetDev.Get (0), 0)->SetAttribute ("Numerology", UintegerValue (numerologyBwp1));
    nrHelper->GetGnbPhy (enbNetDev.Get (0), 0)->SetAttribute ("TxPower", DoubleValue (30.0));
    
    for (auto it = enbNetDev.Begin (); it != enbNetDev.End (); ++it) { DynamicCast<NrGnbNetDevice> (*it)->UpdateConfig (); }
    
    // =======================================================================
    // CORREÇÃO: Ruído e Interferência
    // =======================================================================
    for (uint32_t j = 0; j < ueNetDev.GetN(); ++j) {
        // Potência (Aplica a potência calculada ao UE)
        DynamicCast<NrUeNetDevice> (ueNetDev.Get(j))->GetPhy(0)->SetAttribute("TxPower", DoubleValue(currentTxPowerPerUe[j]));
        DynamicCast<NrUeNetDevice> (ueNetDev.Get(j))->UpdateConfig ();

        // Ruído
        // Em um cenário real de rede celular (OFDMA), a interferência Downlink 
        // de outros usuários (UE-to-UE) não afeta o mesmo subcanal de forma tão agressiva.
        // A lógica anterior calculava o "total_noise" como se o UE recebesse toda a 
        // radiação de quem está perto e inseria isso diretamente no Hardware como
        // um Noise Figure > 40 dB, fazendo o UE descartar as mensagens da gNB.
        
        // Correção Física: Estabelecer o Noise Figure padrão e realista de um receptor.
        double new_nf_db = 5.0; 

        DynamicCast<NrUeNetDevice> (ueNetDev.Get(j))->GetPhy(0)->SetAttribute("NoiseFigure", DoubleValue(new_nf_db));
    }

    Ptr<Node> pgw = epcHelper->GetPgwNode ();
    NodeContainer remoteHostContainer;
    remoteHostContainer.Create (1);
    Ptr<Node> remoteHost = remoteHostContainer.Get (0);
    InternetStackHelper internet;
    internet.Install (remoteHostContainer);
    internet.Install (ueContainer);

    PointToPointHelper p2ph;
    p2ph.SetDeviceAttribute ("DataRate", DataRateValue (DataRate ("100Gb/s")));
    p2ph.SetDeviceAttribute ("Mtu", UintegerValue (2500));
    p2ph.SetChannelAttribute ("Delay", TimeValue (Seconds (0.000)));
    NetDeviceContainer internetDevices = p2ph.Install (pgw, remoteHost);
    Ipv4AddressHelper ipv4h;
    Ipv4StaticRoutingHelper ipv4RoutingHelper;
    ipv4h.SetBase ("1.0.0.0", "255.0.0.0");
    Ipv4InterfaceContainer internetIpIfaces = ipv4h.Assign (internetDevices);
    Ptr<Ipv4StaticRouting> remoteHostStaticRouting = ipv4RoutingHelper.GetStaticRouting (remoteHost->GetObject<Ipv4> ());
    remoteHostStaticRouting->AddNetworkRouteTo (Ipv4Address ("7.0.0.0"), Ipv4Mask ("255.0.0.0"), 1);

    Ipv4InterfaceContainer ueIpIface = epcHelper->AssignUeIpv4Address (NetDeviceContainer (ueNetDev));

    for (uint32_t j = 0; j < ueContainer.GetN(); ++j)
    {
        Ptr<Ipv4StaticRouting> ueStaticRouting = ipv4RoutingHelper.GetStaticRouting (ueContainer.Get(j)->GetObject<Ipv4> ());
        ueStaticRouting->SetDefaultRoute (epcHelper->GetUeDefaultGatewayAddress (), 1);
    }

    nrHelper->AttachToClosestGnb (ueNetDev, enbNetDev);
   
    uint16_t dlPortBase = 1236;
    ApplicationContainer serverApps, clientApps;

    for (uint32_t i = 0; i < ueContainer.GetN(); ++i)
    {
        UdpServerHelper dlPacketSink (dlPortBase + i);
        serverApps.Add (dlPacketSink.Install (ueContainer.Get(i)));

        UdpClientHelper dlClient;
        dlClient.SetAttribute ("RemotePort", UintegerValue (dlPortBase + i));
        dlClient.SetAttribute ("MaxPackets", UintegerValue (0xFFFFFFFF));
        dlClient.SetAttribute ("PacketSize", UintegerValue (udpPacketSize));
        dlClient.SetAttribute ("Interval", TimeValue (Seconds (1.0 / lambdaHT)));
        dlClient.SetAttribute ("RemoteAddress", AddressValue (ueIpIface.GetAddress (i)));
        clientApps.Add (dlClient.Install (remoteHost));
    }

    serverApps.Start (udpAppStartTime);
    clientApps.Start (udpAppStartTime);
    serverApps.Stop (simTime);
    clientApps.Stop (simTime);

    FlowMonitorHelper flowmonHelper;
    Ptr<ns3::FlowMonitor> monitor = flowmonHelper.InstallAll();

    Simulator::Stop (simTime);
    Simulator::Run ();

    // Print per-flow statistics
    monitor->CheckForLostPackets ();
    Ptr<Ipv4FlowClassifier> classifier = DynamicCast<Ipv4FlowClassifier> (flowmonHelper.GetClassifier ());
    FlowMonitor::FlowStatsContainer stats = monitor->GetFlowStats ();
    
    std::ofstream outFile = openResultsFile(seed, ringDistance);

    // --- CÁLCULO DA INTERFERÊNCIA TOTAL DO CENÁRIO ---
    double totalInterferenceW = 0.0;
    for (double w : interferencePerUe) {
        totalInterferenceW += w;
    }
    // Evita log de zero caso não haja interferência
    double totalInterfDbm = (totalInterferenceW > 0) ? (10.0 * std::log10(totalInterferenceW) + 30.0) : -200.0;
    // --------------------------------------------------

    double flowDuration = (simTime - udpAppStartTime).GetSeconds();
    for (auto const& [flowId, stat] : stats) {
        Ipv4FlowClassifier::FiveTuple t = classifier->FindFlow(flowId);
        if (t.destinationPort >= dlPortBase && t.destinationPort < (dlPortBase + ueContainer.GetN())) { 
            uint32_t ueIdx = t.destinationPort - dlPortBase;
            double dr = (double)stat.rxPackets / stat.txPackets * 100;
            double thr = stat.rxBytes * 8.0 / flowDuration / 1e6;
            double lat = (stat.rxPackets > 0) ? 1000 * stat.delaySum.GetSeconds() / stat.rxPackets : 0;
            double jitter = (stat.rxPackets > 0) ? 1000 * stat.jitterSum.GetSeconds() / stat.rxPackets : 0;
            
            // Garantindo os tipos corretos na biblioteca std::pow
            double usedPowerW = std::pow(10.0, currentTxPowerPerUe[ueIdx] / 10.0)/1000.0;
            double energy = usedPowerW * flowDuration;

            // Converter a interferência do usuário para dBm
            double myInterfW = interferencePerUe[ueIdx];
            double myInterfDbm = (myInterfW > 0) ? (10.0 * std::log10(myInterfW) + 30.0) : -200.0;

            std::cout << "UE " << ueContainer.Get(ueIdx)->GetId() 
                      << " | PDR: " << dr << "% | Interf: " << interferencePerUe[ueIdx] << " W\n";

            // Write statistics to CSV file
            outFile << ueContainer.Get(ueIdx)->GetId() << ","
                    << stat.txPackets << "," 
                    << stat.rxPackets << "," 
                    << (100 - dr) << ","
                    << dr << "," 
                    << thr << "," 
                    << lat << "," 
                    << jitter << ","
                    << energy << "," 
                    << distances[ueIdx] << ","
                    << iterationsUsed << ","
                    << currentTxPowerPerUe[ueIdx] << ","
                    << myInterfDbm << "," 
                    << totalInterfDbm << "\n";
        }
    }
    
    // Close the CSV file
    outFile.close();
    Simulator::Destroy();
}   

int main(int argc, char* argv[])
{
    // Set fixed parameters
    double maxTxPower = 30.0; // dBm
    double minTxPower = 0.0;    // dBm
    
    std::vector<int> seeds = {13, 89, 97, 229, 233, 241, 439, 491, 829, 857, 859, 881, 883, 887, 1021};
        
    uint16_t gNbNum = 1;
    uint16_t ueNumPergNb = 12;
    double frequency = 6.8e9;       
        
    CommandLine cmd(__FILE__);
    cmd.AddValue("gNbNum", "Number of gNBs", gNbNum);
    cmd.AddValue("ueNumPergNb", "Number of UEs", ueNumPergNb);
    cmd.Parse(argc, argv);   
    
    // [DIRETÓRIO ATUALIZADO]
    std::string modulesPath = "/home/theo/scratch/myproject/external_modules/";
    
    // 1. Memória Compartilhada (Leitura)
    std::string command0 = "/home/theo/scratch/myproject/external_modules/shared_read_cmd.so";
    int ret0 = std::system(command0.c_str());
    if(ret0 != 0){
        std::cerr << "Failed to run shared_read_cmd.so" << std::endl;
       // exit(1);
    }
        
    for (int seed : seeds) {
        RngSeedManager::SetSeed(seed);
        runSimulation(gNbNum, ueNumPergNb, maxTxPower, minTxPower, 0.0, seed, frequency, argc);
    }
    
    // 2. Memória Compartilhada (Pós-processamento)
    std::string fetch_sort = "/home/theo/scratch/myproject/external_modules/net_fetch_sort.so";
    int sort_ret = std::system(fetch_sort.c_str());
    if(sort_ret != 0){
        std::cerr << "Failed to find net_fetch_sort executable file" << std::endl;
        //exit(1);
    }
    
    std::string select_stats = "/home/theo/scratch/myproject/external_modules/net_select_stats.so";
    int select_ret = std::system(select_stats.c_str());
    if(select_ret != 0){
        std::cerr << "Failed to find net_select_stats executable file" << std::endl;
        //exit(1);
    } 
    
    std::string command = "/home/theo/scratch/myproject/external_modules/shared_write_dr.so";
    int ret = std::system(command.c_str());
    if(ret != 0){
        std::cerr << "Failed to find shared_write_dr executable file" << std::endl;
        //exit(1);
    }
    
    std::string command2 = "/home/theo/scratch/myproject/external_modules/shared_write_cmd.so";
    int ret2 = std::system(command2.c_str());
    if(ret2 != 0){
        std::cerr << "Failed to find shared_write_cmd writer executable file" << std::endl;
        //exit(1);
    } 
    
    return 0;
}